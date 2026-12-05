# Builds a pinned OpenSSL as static libraries at configure time, so that
# MariaDB Connector/C's find_package(OpenSSL) resolves real files instead of
# future build products, and nothing from the system can be picked up.
#
# macOS: one build per CMAKE_OSX_ARCHITECTURES entry, merged with lipo into
# universal libssl.a / libcrypto.a. Other hosts (native tests only): one build
# for the host.
#
# The source is the official release tarball, verified by SHA-256. It is not a
# submodule: OpenSSL's own submodules (test suites, fuzz corpora, quiche) would
# be cloned by every recursive checkout.

set(FDM_OPENSSL_VERSION "3.5.10")
set(FDM_OPENSSL_SHA256 "809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03")
set(FDM_OPENSSL_URL
    "https://github.com/openssl/openssl/releases/download/openssl-${FDM_OPENSSL_VERSION}/openssl-${FDM_OPENSSL_VERSION}.tar.gz")

# Static, library-only, no loadable modules or engines, nothing read from
# the build machine at run time.
set(FDM_OPENSSL_OPTIONS
    no-shared no-module no-dso no-engine no-legacy no-apps no-tests no-docs
    no-zlib no-comp no-ui-console no-autoload-config)

set(_ossl_root "${CMAKE_BINARY_DIR}/openssl-${FDM_OPENSSL_VERSION}")
set(_ossl_prefix "${_ossl_root}/install")

if(APPLE)
    set(_ossl_archs ${CMAKE_OSX_ARCHITECTURES})
    if(NOT _ossl_archs)
        set(_ossl_archs ${CMAKE_HOST_SYSTEM_PROCESSOR})
    endif()
    if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
        message(FATAL_ERROR "CMAKE_OSX_DEPLOYMENT_TARGET must be set to build the bundled OpenSSL")
    endif()
else()
    set(_ossl_archs host)
endif()
list(SORT _ossl_archs)
string(JOIN ";" _ossl_stamp_text ${FDM_OPENSSL_VERSION} ${FDM_OPENSSL_SHA256} ${_ossl_archs}
       ${CMAKE_OSX_DEPLOYMENT_TARGET} ${FDM_OPENSSL_OPTIONS} ${CMAKE_C_COMPILER})
set(_ossl_stamp "${_ossl_prefix}/fdm-openssl.stamp")

set(_ossl_current "")
if(EXISTS "${_ossl_stamp}")
    file(READ "${_ossl_stamp}" _ossl_current)
endif()

if(NOT _ossl_current STREQUAL _ossl_stamp_text)
    find_program(FDM_PERL perl REQUIRED)
    find_program(FDM_MAKE NAMES gmake make REQUIRED)
    cmake_host_system_information(RESULT _jobs QUERY NUMBER_OF_LOGICAL_CORES)

    file(REMOVE_RECURSE "${_ossl_root}")
    set(_tarball "${_ossl_root}/openssl-${FDM_OPENSSL_VERSION}.tar.gz")
    message(STATUS "Downloading OpenSSL ${FDM_OPENSSL_VERSION}")
    file(DOWNLOAD "${FDM_OPENSSL_URL}" "${_tarball}"
         EXPECTED_HASH SHA256=${FDM_OPENSSL_SHA256} TLS_VERIFY ON STATUS _dl)
    list(GET _dl 0 _dl_code)
    if(NOT _dl_code EQUAL 0)
        message(FATAL_ERROR "OpenSSL download failed: ${_dl}")
    endif()
    file(ARCHIVE_EXTRACT INPUT "${_tarball}" DESTINATION "${_ossl_root}")
    set(_src "${_ossl_root}/openssl-${FDM_OPENSSL_VERSION}")

    set(_arch_prefixes "")
    foreach(_arch IN LISTS _ossl_archs)
        set(_build "${_ossl_root}/build-${_arch}")
        set(_arch_prefix "${_ossl_root}/install-${_arch}")
        file(MAKE_DIRECTORY "${_build}")
        if(APPLE)
            if(_arch STREQUAL "arm64")
                set(_target darwin64-arm64-cc)
            elseif(_arch STREQUAL "x86_64")
                set(_target darwin64-x86_64-cc)
            else()
                message(FATAL_ERROR "Unsupported macOS architecture for OpenSSL: ${_arch}")
            endif()
            set(_configure "${FDM_PERL}" "${_src}/Configure" ${_target})
            set(_cflags "-mmacosx-version-min=${CMAKE_OSX_DEPLOYMENT_TARGET}")
        else()
            set(_configure "${FDM_PERL}" "${_src}/Configure")
            set(_cflags "-fPIC")
        endif()
        message(STATUS "Configuring OpenSSL ${FDM_OPENSSL_VERSION} (${_arch})")
        execute_process(
            COMMAND ${CMAKE_COMMAND} -E env "CC=${CMAKE_C_COMPILER}" "CFLAGS=${_cflags}"
                    ${_configure} ${FDM_OPENSSL_OPTIONS} "--prefix=${_arch_prefix}" "--libdir=lib"
                    "--openssldir=/nonexistent/fdm-openssl"
            WORKING_DIRECTORY "${_build}" RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _out)
        if(NOT _rc EQUAL 0)
            message(FATAL_ERROR "OpenSSL Configure failed for ${_arch}:\n${_out}")
        endif()
        message(STATUS "Building OpenSSL ${FDM_OPENSSL_VERSION} (${_arch})")
        execute_process(COMMAND "${FDM_MAKE}" -j${_jobs} build_libs
                        WORKING_DIRECTORY "${_build}" RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _out)
        if(NOT _rc EQUAL 0)
            message(FATAL_ERROR "OpenSSL build failed for ${_arch}:\n${_out}")
        endif()
        execute_process(COMMAND "${FDM_MAKE}" install_dev
                        WORKING_DIRECTORY "${_build}" RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _out)
        if(NOT _rc EQUAL 0)
            message(FATAL_ERROR "OpenSSL install failed for ${_arch}:\n${_out}")
        endif()
        list(APPEND _arch_prefixes "${_arch_prefix}")
    endforeach()

    list(GET _arch_prefixes 0 _first)
    file(MAKE_DIRECTORY "${_ossl_prefix}/lib")
    file(COPY "${_first}/include" DESTINATION "${_ossl_prefix}")
    # One header tree serves every architecture only if the generated headers agree.
    foreach(_other IN LISTS _arch_prefixes)
        foreach(_header configuration.h opensslv.h)
            file(SHA256 "${_first}/include/openssl/${_header}" _a)
            file(SHA256 "${_other}/include/openssl/${_header}" _b)
            if(NOT _a STREQUAL _b)
                message(FATAL_ERROR "OpenSSL ${_header} differs between architectures")
            endif()
        endforeach()
    endforeach()
    foreach(_lib libssl.a libcrypto.a)
        list(LENGTH _arch_prefixes _count)
        if(APPLE AND _count GREATER 1)
            set(_inputs "")
            foreach(_p IN LISTS _arch_prefixes)
                list(APPEND _inputs "${_p}/lib/${_lib}")
            endforeach()
            execute_process(COMMAND lipo -create ${_inputs} -output "${_ossl_prefix}/lib/${_lib}"
                            RESULT_VARIABLE _rc)
            if(NOT _rc EQUAL 0)
                message(FATAL_ERROR "lipo failed for ${_lib}")
            endif()
        else()
            file(COPY "${_first}/lib/${_lib}" DESTINATION "${_ossl_prefix}/lib")
        endif()
    endforeach()
    file(COPY "${_src}/LICENSE.txt" DESTINATION "${_ossl_prefix}")
    file(WRITE "${_ossl_stamp}" "${_ossl_stamp_text}")
endif()

# Resolve exactly these files; never fall back to a system or Homebrew copy.
set(OPENSSL_ROOT_DIR "${_ossl_prefix}" CACHE PATH "" FORCE)
set(OPENSSL_USE_STATIC_LIBS TRUE)
set(OPENSSL_INCLUDE_DIR "${_ossl_prefix}/include" CACHE PATH "" FORCE)
set(OPENSSL_SSL_LIBRARY "${_ossl_prefix}/lib/libssl.a" CACHE FILEPATH "" FORCE)
set(OPENSSL_CRYPTO_LIBRARY "${_ossl_prefix}/lib/libcrypto.a" CACHE FILEPATH "" FORCE)
find_package(OpenSSL ${FDM_OPENSSL_VERSION} EXACT REQUIRED)
foreach(_var OPENSSL_INCLUDE_DIR OPENSSL_SSL_LIBRARY OPENSSL_CRYPTO_LIBRARY)
    string(FIND "${${_var}}" "${_ossl_prefix}" _pos)
    if(NOT _pos EQUAL 0)
        message(FATAL_ERROR "${_var} resolved outside the bundled OpenSSL: ${${_var}}")
    endif()
endforeach()
if(NOT OPENSSL_VERSION STREQUAL FDM_OPENSSL_VERSION)
    message(FATAL_ERROR "Bundled OpenSSL reports version ${OPENSSL_VERSION}, expected ${FDM_OPENSSL_VERSION}")
endif()
