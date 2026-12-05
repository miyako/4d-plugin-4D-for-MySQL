#include "mysql-4dplugin.h"

#include <cstring>
#include <limits>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#endif

#include "compatibility/picture_codec.h"
#include "compatibility/unicode.h"
#include "core/engine.h"

using fdm::BoundValue;
using fdm::Engine;
using fdm::ImageFormat;

namespace {

// Upper bound on representations inspected in one 4D Picture.
constexpr PA_long32 kMaxPictureRepresentations = 64;

// 4D command numbers used through PA_ExecuteCommandByID.
constexpr PA_long32 kCommandPictureToBlob = 692;  // PICTURE TO BLOB(picture; blob; codec)

bool g_connector_available = true;
std::string g_connector_unavailable_reason;

// --- text ---------------------------------------------------------------

std::string text_param(PA_PluginParameters params, short index) {
    PA_Unistring* u = PA_GetStringParameter(params, index);  // runtime-owned: never dispose
    if (!u) return {};
    return fdm::utf16_to_utf8(reinterpret_cast<const char16_t*>(PA_GetUnistring(u)),
                              static_cast<std::size_t>(PA_GetUnistringLength(u)));
}

// PA_ReturnString and PA_SetUnistring take a NUL-terminated buffer, so text
// handed back to 4D ends at the first U+0000 (SDK limitation, documented in
// docs/compatibility-matrix.md).
void return_text(PA_PluginParameters params, const std::string& utf8) {
    std::u16string u = fdm::utf8_to_utf16(utf8);
    PA_ReturnString(params, reinterpret_cast<PA_Unichar*>(const_cast<char16_t*>(u.c_str())));
}

// Writes a Text output parameter (manifest &T) in place.
void set_text_param(PA_PluginParameters params, short index, const std::string& utf8) {
    PA_Unistring* target = PA_GetStringParameter(params, index);  // runtime-owned: never dispose
    if (!target) return;
    std::u16string u = fdm::utf8_to_utf16(utf8);
    PA_SetUnistring(target, reinterpret_cast<PA_Unichar*>(const_cast<char16_t*>(u.c_str())));
}

// Writes a BLOB output parameter (manifest &O). The new handle belongs to 4D
// after the call (PA_SetBlobHandleParameter documentation).
bool set_blob_param(PA_PluginParameters params, short index, const std::string& bytes) {
    PA_Handle h = PA_NewHandle(static_cast<PA_long32>(bytes.size()));
    if (!h) return false;
    if (!bytes.empty()) {
        char* p = PA_LockHandle(h);
        if (!p) {
            PA_DisposeHandle(h);
            return false;
        }
        std::memcpy(p, bytes.data(), bytes.size());
        PA_UnlockHandle(h);
    }
    PA_SetBlobHandleParameter(params, index, h);
    return true;
}

// --- handles ------------------------------------------------------------

bool copy_handle(PA_Handle h, std::string& out) {
    out.clear();
    if (!h) return true;
    PA_long32 size = PA_GetHandleSize(h);
    if (size <= 0) return true;
    char* p = PA_LockHandle(h);
    if (!p) return false;
    out.assign(p, static_cast<std::size_t>(size));
    PA_UnlockHandle(h);
    return true;
}

// --- pictures -----------------------------------------------------------

// Exports the picture as PNG with PICTURE TO BLOB (4D's own encoder).
bool export_png(PA_Picture picture, std::string& out) {
    out.clear();
    PA_Variable args[3];
    std::memset(args, 0, sizeof args);
    args[0] = PA_CreateVariable(eVK_Picture);
    PA_SetPictureVariable(&args[0], PA_DuplicatePicture(picture, 1));  // retained; released by PA_ClearVariable
    args[1] = PA_CreateVariable(eVK_Blob);
    std::u16string codec = u".png";
    PA_Unistring codec_string = PA_CreateUnistring(reinterpret_cast<PA_Unichar*>(const_cast<char16_t*>(codec.c_str())));
    args[2] = PA_CreateVariable(eVK_Unistring);
    PA_SetStringVariable(&args[2], &codec_string);  // owned by the variable from here on

    PA_ExecuteCommandByID(kCommandPictureToBlob, args, 3);
    bool ok = PA_GetLastError() == eER_NoErr && copy_handle(PA_GetBlobHandleVariable(args[1]), out);
    for (auto& a : args) PA_ClearVariable(&a);
    return ok && !out.empty();
}

// Encodes a 4D Picture as one ordinary image file by the fixed priority
// PNG > PDF > SVG > TIFF > BMP > JPEG > GIF, exporting PNG only when none of
// these representations is embedded. The chosen representation's bytes are
// taken as stored, without transcoding.
bool picture_to_file(PA_Picture picture, std::string& out, std::string& error) {
    out.clear();
    if (!picture) {
        error = "Picture is empty";
        return false;
    }
    std::vector<std::string> descriptors;
    for (PA_long32 i = 1; i <= kMaxPictureRepresentations; ++i) {
        PA_Unistring u = PA_GetPictureData(picture, i, nullptr);
        if (PA_GetLastError() != eER_NoErr) break;
        descriptors.push_back(fdm::utf16_to_utf8(reinterpret_cast<const char16_t*>(u.fString),
                                                 static_cast<std::size_t>(u.fLength)));
    }
    if (descriptors.empty()) {
        error = "Picture is empty";
        return false;
    }

    int chosen = fdm::select_representation(descriptors);
    if (chosen < 0) {
        if (!export_png(picture, out)) {
            error = "Picture could not be exported as PNG";
            return false;
        }
        std::string reason;
        if (fdm::validate_image(reinterpret_cast<const unsigned char*>(out.data()), out.size(), reason) !=
            ImageFormat::png) {
            error = "PNG export produced invalid data: " + reason;
            return false;
        }
        return true;
    }

    const ImageFormat expected = fdm::format_from_codec_descriptor(descriptors[static_cast<std::size_t>(chosen)]);
    PA_Handle h = PA_NewHandle(0);
    if (!h) {
        error = "Out of memory";
        return false;
    }
    PA_GetPictureData(picture, chosen + 1, h);
    bool ok = PA_GetLastError() == eER_NoErr && copy_handle(h, out);
    PA_DisposeHandle(h);
    if (!ok || out.empty()) {
        error = std::string("The embedded ") + fdm::image_format_name(expected) + " representation could not be extracted";
        out.clear();
        return false;
    }
    // A listed format whose bytes are not that format is an extraction
    // failure, never silently replaced by another encoding.
    std::string reason;
    if (fdm::validate_image(reinterpret_cast<const unsigned char*>(out.data()), out.size(), reason) != expected) {
        error = std::string("The embedded ") + fdm::image_format_name(expected) +
                " representation is not a valid file: " + reason;
        out.clear();
        return false;
    }
    return true;
}

// --- common -------------------------------------------------------------

void add_parameter(PA_PluginParameters params, BoundValue value) {
    PA_long32 conn = PA_GetLongParameter(params, 1);
    Engine::instance().add_parameter(conn, text_param(params, 2), std::move(value));
}

#if defined(FDM_DELAYLOAD_CONNECTOR)
// libmariadb.dll is delay-loaded. Load it from the plugin's own folder by
// full path before any Connector/C call, so the delay-load helper finds it
// and Windows never searches the 4D application folder or PATH for it.
void preload_connector() {
    HMODULE self = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&preload_connector), &self)) {
        g_connector_available = false;
        g_connector_unavailable_reason = "Cannot locate the plugin module";
        return;
    }
    std::wstring path(32768, L'\0');
    DWORD len = GetModuleFileNameW(self, path.data(), static_cast<DWORD>(path.size()));
    if (len == 0 || len >= path.size()) {
        g_connector_available = false;
        g_connector_unavailable_reason = "Cannot locate the plugin module";
        return;
    }
    path.resize(len);
    path = path.substr(0, path.find_last_of(L"\\/") + 1) + L"libmariadb.dll";
    if (!LoadLibraryExW(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH)) {
        g_connector_available = false;
        g_connector_unavailable_reason = "libmariadb.dll could not be loaded from the plugin folder";
    }
}
#endif

}  // namespace

// ---------------------------------------------------------------------------
// Entry point
// ---------------------------------------------------------------------------

void PluginMain(PA_long32 selector, PA_PluginParameters params) {
    using namespace mysql_plugin;
    try {
        switch (selector) {
            case kInitPlugin:
            case kServerInitPlugin:
#if defined(FDM_DELAYLOAD_CONNECTOR)
                preload_connector();
#endif
                break;
            case kDeinitPlugin:
            case kServerDeinitPlugin:
                Engine::instance().shutdown();
                if (g_connector_available) fdm::client_library_end();
                break;
            case kCloseProcess:
                Engine::instance().forget_context(PA_GetCurrentProcessNumber());
                break;

            case 1: MySQL_Connect(params); break;
            case 2: MySQL_LastConnectFailure(params); break;
            case 3: MySQL_Close(params); break;
            case 4: MySQL_AddIntegerParameter(params); break;
            case 5: MySQL_AddLongintParameter(params); break;
            case 6: MySQL_AddRealParameter(params); break;
            case 7: MySQL_AddStringParameter(params); break;
            case 8: MySQL_AddTextParameter(params); break;
            case 9: MySQL_AddDateParameter(params); break;
            case 10: MySQL_AddPictureParameter(params); break;
            case 11: MySQL_AddBlobParameter(params); break;
            case 12: MySQL_Select(params); break;
            case 13: MySQL_Execute(params); break;
            case 14: MySQL_ErrorCode(params); break;
            case 15: MySQL_ErrorString(params); break;
            case 16: MySQL_FieldCount(params); break;
            case 17: MySQL_GetFieldName(params); break;
            case 18: MySQL_NextRow(params); break;
            case 19: MySQL_GetStringField(params); break;
            case 20: MySQL_GetDateField(params); break;
            case 21: MySQL_GetIntegerField(params); break;
            case 22: MySQL_GetLongIntField(params); break;
            case 23: MySQL_GetTextField(params); break;
            case 24: MySQL_GetRealField(params); break;
            case 25: MySQL_GetTimeField(params); break;
            case 26: MySQL_GetPictureField(params); break;
            case 27: MySQL_GetBlobField(params); break;
            case 28: MySQL_CloseSelect(params); break;
            default: break;
        }
    } catch (...) {
        // Never let a C++ exception (e.g. std::bad_alloc) unwind into 4D.
    }
}

namespace mysql_plugin {

// --- connection lifecycle -------------------------------------------------

void MySQL_Connect(PA_PluginParameters params) {
    std::string server = text_param(params, 1);
    std::string database = text_param(params, 2);
    std::string user = text_param(params, 3);
    std::string password = text_param(params, 4);
    if (!g_connector_available) {
        Engine::instance().set_connect_failure(PA_GetCurrentProcessNumber(), g_connector_unavailable_reason);
        PA_ReturnLong(params, 0);
        return;
    }
    PA_ReturnLong(params, Engine::instance().connect(PA_GetCurrentProcessNumber(), server, database, user, password));
}

void MySQL_LastConnectFailure(PA_PluginParameters params) {
    return_text(params, Engine::instance().last_connect_failure(PA_GetCurrentProcessNumber()));
}

void MySQL_Close(PA_PluginParameters params) { Engine::instance().close(PA_GetLongParameter(params, 1)); }

// --- parameters -------------------------------------------------------------

void MySQL_AddIntegerParameter(PA_PluginParameters params) {
    add_parameter(params, BoundValue::make_int16(PA_GetLongParameter(params, 3)));
}

void MySQL_AddLongintParameter(PA_PluginParameters params) {
    add_parameter(params, BoundValue::make_int32(PA_GetLongParameter(params, 3)));
}

void MySQL_AddRealParameter(PA_PluginParameters params) {
    add_parameter(params, BoundValue::make_real(PA_GetDoubleParameter(params, 3)));
}

void MySQL_AddStringParameter(PA_PluginParameters params) {
    add_parameter(params, BoundValue::make_text(text_param(params, 3)));
}

void MySQL_AddTextParameter(PA_PluginParameters params) {
    add_parameter(params, BoundValue::make_text(text_param(params, 3)));
}

void MySQL_AddDateParameter(PA_PluginParameters params) {
    short day = 0, month = 0, year = 0;
    PA_GetDateParameter(params, 3, &day, &month, &year);
    add_parameter(params, BoundValue::make_date(day, month, year));
}

void MySQL_AddPictureParameter(PA_PluginParameters params) {
    PA_long32 conn = PA_GetLongParameter(params, 1);
    if (!Engine::instance().is_connection(conn)) return;
    std::string bytes, error;
    if (!picture_to_file(PA_GetPictureParameter(params, 3), bytes, error)) {
        Engine::instance().set_error(conn, fdm::kErrPictureExtraction, error);
        return;
    }
    add_parameter(params, BoundValue::make_bytes(std::move(bytes)));
}

void MySQL_AddBlobParameter(PA_PluginParameters params) {
    PA_long32 conn = PA_GetLongParameter(params, 1);
    if (!Engine::instance().is_connection(conn)) return;
    std::string bytes;
    if (!copy_handle(PA_GetBlobHandleParameter(params, 3), bytes)) {
        Engine::instance().set_error(conn, fdm::kErrInternal, "BLOB could not be read");
        return;
    }
    add_parameter(params, BoundValue::make_bytes(std::move(bytes)));
}

// --- execution --------------------------------------------------------------

void MySQL_Select(PA_PluginParameters params) {
    PA_ReturnLong(params, Engine::instance().select(PA_GetLongParameter(params, 1), text_param(params, 2)));
}

void MySQL_Execute(PA_PluginParameters params) {
    Engine::instance().execute(PA_GetLongParameter(params, 1), text_param(params, 2));
}

// --- errors and metadata ----------------------------------------------------

void MySQL_ErrorCode(PA_PluginParameters params) {
    PA_ReturnLong(params, Engine::instance().error_code(PA_GetLongParameter(params, 1)));
}

void MySQL_ErrorString(PA_PluginParameters params) {
    return_text(params, Engine::instance().error_string(PA_GetLongParameter(params, 1)));
}

void MySQL_FieldCount(PA_PluginParameters params) {
    PA_ReturnLong(params, Engine::instance().field_count(PA_GetLongParameter(params, 1)));
}

void MySQL_GetFieldName(PA_PluginParameters params) {
    set_text_param(params, 3,
                   Engine::instance().field_name(PA_GetLongParameter(params, 1), PA_GetLongParameter(params, 2)));
}

// --- rows -----------------------------------------------------------------

void MySQL_NextRow(PA_PluginParameters params) {
    PA_ReturnLong(params, Engine::instance().next_row(PA_GetLongParameter(params, 1)));
}

// Every getter returns its value through the third parameter, as in the 2004
// manual: MySQL_GetLongIntField(selectID; fieldIndex; fieldValue). On failure
// the output receives the type's empty value (the Picture output excepted:
// see MySQL_GetPictureField).

void MySQL_GetStringField(PA_PluginParameters params) {
    set_text_param(params, 3,
                   Engine::instance().get_text(PA_GetLongParameter(params, 1), PA_GetLongParameter(params, 2)));
}

void MySQL_GetDateField(PA_PluginParameters params) {
    fdm::DateParts d = Engine::instance().get_date(PA_GetLongParameter(params, 1), PA_GetLongParameter(params, 2));
    PA_SetLongParameter(params, 3, d.day);
    PA_SetLongParameter(params, 4, d.month);
    PA_SetLongParameter(params, 5, d.year);
}

void MySQL_GetIntegerField(PA_PluginParameters params) {
    PA_SetLongParameter(params, 3,
                        Engine::instance().get_integer(PA_GetLongParameter(params, 1), PA_GetLongParameter(params, 2)));
}

void MySQL_GetLongIntField(PA_PluginParameters params) {
    PA_SetLongParameter(params, 3,
                        Engine::instance().get_longint(PA_GetLongParameter(params, 1), PA_GetLongParameter(params, 2)));
}

void MySQL_GetTextField(PA_PluginParameters params) {
    set_text_param(params, 3,
                   Engine::instance().get_text(PA_GetLongParameter(params, 1), PA_GetLongParameter(params, 2)));
}

void MySQL_GetRealField(PA_PluginParameters params) {
    PA_SetDoubleParameter(params, 3,
                          Engine::instance().get_real(PA_GetLongParameter(params, 1), PA_GetLongParameter(params, 2)));
}

void MySQL_GetTimeField(PA_PluginParameters params) {
    fdm::TimeParts t = Engine::instance().get_time(PA_GetLongParameter(params, 1), PA_GetLongParameter(params, 2));
    PA_SetLongParameter(params, 3, t.hour);
    PA_SetLongParameter(params, 4, t.minute);
    PA_SetLongParameter(params, 5, t.second);
}

// The SDK documents no way to create an empty Picture, so when no image can
// be produced the caller's variable is left unchanged and MySQL_ErrorCode
// reports why.
void MySQL_GetPictureField(PA_PluginParameters params) {
    PA_long32 select_id = PA_GetLongParameter(params, 1);
    std::string bytes;
    ImageFormat format;
    if (!Engine::instance().get_picture(select_id, PA_GetLongParameter(params, 2), bytes, format)) return;
    if (bytes.size() > static_cast<std::size_t>(std::numeric_limits<PA_long32>::max())) {
        Engine::instance().set_select_error(select_id, fdm::kErrValueTooLarge, "Image is larger than 2 GiB");
        return;
    }
    PA_Picture picture = PA_CreatePicture(bytes.data(), static_cast<PA_long32>(bytes.size()));
    if (!picture || PA_GetLastError() != eER_NoErr) {
        // The bytes passed signature validation but 4D could not import them.
        Engine::instance().set_select_error(select_id, fdm::kErrPictureFormat,
                                            std::string("4D could not import the ") + fdm::image_format_name(format) +
                                                " image");
        return;
    }
    PA_SetPictureParameter(params, 3, picture);  // disposes the old value; 4D owns the new one
}

void MySQL_GetBlobField(PA_PluginParameters params) {
    PA_long32 select_id = PA_GetLongParameter(params, 1);
    std::string bytes = Engine::instance().get_blob(select_id, PA_GetLongParameter(params, 2));
    if (bytes.size() > static_cast<std::size_t>(std::numeric_limits<PA_long32>::max())) {
        Engine::instance().set_select_error(select_id, fdm::kErrValueTooLarge, "BLOB is larger than 2 GiB");
        bytes.clear();
    }
    if (!set_blob_param(params, 3, bytes))
        Engine::instance().set_select_error(select_id, fdm::kErrInternal, "Could not allocate the BLOB");
}

void MySQL_CloseSelect(PA_PluginParameters params) { Engine::instance().close_select(PA_GetLongParameter(params, 1)); }

}  // namespace mysql_plugin
