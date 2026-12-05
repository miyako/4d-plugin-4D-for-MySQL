#include "../../compatibility/picture_codec.h"
#include "fixtures.h"
#include "test.h"

using namespace fdm;

namespace {
ImageFormat validate(const std::string& bytes, std::string* why = nullptr) {
    std::string reason;
    ImageFormat f = validate_image(reinterpret_cast<const unsigned char*>(bytes.data()), bytes.size(), reason);
    if (why) *why = reason;
    return f;
}
}  // namespace

TEST_CASE("picture: priority PNG > PDF > SVG > TIFF > BMP > JPEG > GIF") {
    CHECK_EQ(select_representation({".jpg;image/jpeg", ".png;image/png;public.png"}), 1);
    CHECK_EQ(select_representation({".svg;image/svg+xml", ".pdf;application/pdf"}), 1);
    CHECK_EQ(select_representation({".tif;image/tiff", "image/svg+xml"}), 1);
    CHECK_EQ(select_representation({".gif", ".jpg", ".bmp", ".tiff"}), 3);
    CHECK_EQ(select_representation({".gif", ".jpg", ".bmp"}), 2);
    CHECK_EQ(select_representation({".gif", ".jpg"}), 1);
    CHECK_EQ(select_representation({".gif"}), 0);
    CHECK_EQ(select_representation({".emf;image/x-emf"}), -1);  // EMF excluded -> PNG export
    CHECK_EQ(select_representation({"com.apple.pict"}), -1);
    CHECK_EQ(select_representation({}), -1);
}

TEST_CASE("picture: codec descriptors by extension, MIME or UTI, any case") {
    CHECK(format_from_codec_descriptor("public.png") == ImageFormat::png);
    CHECK(format_from_codec_descriptor("IMAGE/JPEG") == ImageFormat::jpeg);
    CHECK(format_from_codec_descriptor("com.adobe.pdf;.pdf") == ImageFormat::pdf);
    CHECK(format_from_codec_descriptor(" .tiff ") == ImageFormat::tiff);
    CHECK(format_from_codec_descriptor("com.microsoft.bmp") == ImageFormat::bmp);
    CHECK(format_from_codec_descriptor("com.compuserve.gif") == ImageFormat::gif);
    CHECK(format_from_codec_descriptor(".emf;image/x-emf") == ImageFormat::none);
    CHECK(format_from_codec_descriptor("") == ImageFormat::none);
}

TEST_CASE("picture: all seven fixture formats detected and validated") {
    struct { const char* file; ImageFormat f; } cases[] = {
        {"sample.png", ImageFormat::png}, {"sample.pdf", ImageFormat::pdf}, {"sample.svg", ImageFormat::svg},
        {"sample.tif", ImageFormat::tiff}, {"sample.bmp", ImageFormat::bmp}, {"sample.jpg", ImageFormat::jpeg},
        {"sample.gif", ImageFormat::gif},
    };
    for (auto& c : cases) {
        std::string bytes = read_fixture(c.file);
        CHECK(!bytes.empty());
        std::string why;
        CHECK(validate(bytes, &why) == c.f);
        if (!why.empty()) std::cerr << c.file << ": " << why << "\n";
    }
}

TEST_CASE("picture: truncated files are rejected") {
    for (const char* file : {"sample.png", "sample.pdf", "sample.svg", "sample.tif", "sample.bmp", "sample.jpg", "sample.gif"}) {
        std::string bytes = read_fixture(file);
        std::string cut = bytes.substr(0, bytes.size() / 2);
        std::string why;
        CHECK(validate(cut, &why) == ImageFormat::none);
        CHECK(!why.empty());
    }
}

TEST_CASE("picture: empty and arbitrary bytes are not images") {
    std::string why;
    CHECK(validate("", &why) == ImageFormat::none);
    CHECK(why.find("empty") != std::string::npos);
    CHECK(validate(std::string("\x00\x7F\x80\xFF", 4)) == ImageFormat::none);
    CHECK(validate("hello world") == ImageFormat::none);
    CHECK(validate("<html><body/></html>") == ImageFormat::none);
    CHECK(validate("<svgfoo/>") == ImageFormat::none);
}

TEST_CASE("picture: SVG variants") {
    CHECK(validate("<svg xmlns=\"http://www.w3.org/2000/svg\"/>") == ImageFormat::svg);
    CHECK(validate("\xEF\xBB\xBF  <svg width=\"1\"></svg>\n") == ImageFormat::svg);
    CHECK(validate("<!-- c --><!DOCTYPE svg><svg></svg>") == ImageFormat::svg);
    CHECK(validate("<svg width=\"1\">") == ImageFormat::none);
}
