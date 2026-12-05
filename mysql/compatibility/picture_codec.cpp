#include "picture_codec.h"

#include <cstring>

namespace fdm {

namespace {

std::string lower(std::string s) {
    for (auto& c : s)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return s;
}

std::string trim(const std::string& s) {
    std::size_t b = 0, e = s.size();
    while (b < e && (s[b] == ' ' || s[b] == '\t')) ++b;
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t')) --e;
    return s.substr(b, e - b);
}

ImageFormat format_from_token(const std::string& raw) {
    const std::string t = lower(trim(raw));
    struct Entry {
        const char* token;
        ImageFormat format;
    };
    static const Entry table[] = {
        {".png", ImageFormat::png},   {"image/png", ImageFormat::png},     {"public.png", ImageFormat::png},
        {".pdf", ImageFormat::pdf},   {"application/pdf", ImageFormat::pdf}, {"com.adobe.pdf", ImageFormat::pdf},
        {".svg", ImageFormat::svg},   {"image/svg+xml", ImageFormat::svg}, {"public.svg-image", ImageFormat::svg},
        {".tif", ImageFormat::tiff},  {".tiff", ImageFormat::tiff},        {"image/tiff", ImageFormat::tiff},
        {"public.tiff", ImageFormat::tiff},
        {".bmp", ImageFormat::bmp},   {"image/bmp", ImageFormat::bmp},     {"com.microsoft.bmp", ImageFormat::bmp},
        {"image/x-ms-bmp", ImageFormat::bmp},
        {".jpg", ImageFormat::jpeg},  {".jpeg", ImageFormat::jpeg},        {"image/jpeg", ImageFormat::jpeg},
        {"public.jpeg", ImageFormat::jpeg},
        {".gif", ImageFormat::gif},   {"image/gif", ImageFormat::gif},     {"com.compuserve.gif", ImageFormat::gif},
    };
    for (const auto& e : table)
        if (t == e.token) return e.format;
    return ImageFormat::none;
}

int priority(ImageFormat f) {
    switch (f) {
        case ImageFormat::png: return 0;
        case ImageFormat::pdf: return 1;
        case ImageFormat::svg: return 2;
        case ImageFormat::tiff: return 3;
        case ImageFormat::bmp: return 4;
        case ImageFormat::jpeg: return 5;
        case ImageFormat::gif: return 6;
        default: return 1000;
    }
}

bool starts_with(const unsigned char* d, std::size_t n, const char* sig, std::size_t sig_len) {
    return n >= sig_len && std::memcmp(d, sig, sig_len) == 0;
}

// Finds `needle` in the last `window` bytes.
bool tail_contains(const unsigned char* d, std::size_t n, const char* needle, std::size_t window) {
    std::size_t len = std::strlen(needle);
    if (n < len) return false;
    std::size_t start = n > window ? n - window : 0;
    for (std::size_t i = n - len + 1; i-- > start;)
        if (std::memcmp(d + i, needle, len) == 0) return true;
    return false;
}

// Text prefix of an SVG document after an optional BOM and whitespace.
std::size_t skip_bom_ws(const unsigned char* d, std::size_t n) {
    std::size_t i = 0;
    if (n >= 3 && d[0] == 0xEF && d[1] == 0xBB && d[2] == 0xBF) i = 3;
    while (i < n && (d[i] == ' ' || d[i] == '\t' || d[i] == '\r' || d[i] == '\n')) ++i;
    return i;
}

bool looks_like_svg(const unsigned char* d, std::size_t n) {
    std::size_t i = skip_bom_ws(d, n);
    if (i >= n || d[i] != '<') return false;
    // Look for "<svg" within the first 4 KiB (after an XML declaration,
    // comments or a DOCTYPE).
    std::size_t limit = n < i + 4096 ? n : i + 4096;
    for (std::size_t k = i; k + 4 <= limit; ++k) {
        if (std::memcmp(d + k, "<svg", 4) == 0) {
            if (k + 4 == n) return true;
            unsigned char c = d[k + 4];
            if (c == ' ' || c == '>' || c == '\t' || c == '\r' || c == '\n' || c == '/' || c == ':') return true;
        }
    }
    return false;
}

uint32_t le32(const unsigned char* p) {
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) | (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}
uint32_t be32(const unsigned char* p) {
    return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) | static_cast<uint32_t>(p[3]);
}

// Checks the first IFD of a TIFF file and that every strip or tile it
// references lies inside the data.
bool tiff_extents_ok(const unsigned char* d, std::size_t n) {
    const bool le = d[0] == 'I';
    auto u16 = [&](std::size_t off) -> uint32_t {
        return le ? (static_cast<uint32_t>(d[off]) | (static_cast<uint32_t>(d[off + 1]) << 8))
                  : ((static_cast<uint32_t>(d[off]) << 8) | static_cast<uint32_t>(d[off + 1]));
    };
    auto u32 = [&](std::size_t off) -> uint32_t { return le ? le32(d + off) : be32(d + off); };

    if (n < 8) return false;
    const std::size_t ifd = u32(4);
    if (ifd < 8 || ifd + 2 > n) return false;
    const std::size_t count = u16(ifd);
    if (count == 0 || ifd + 2 + count * 12 + 4 > n) return false;

    // Reads value `i` of an entry (SHORT or LONG), inline or at its offset.
    auto value_at = [&](std::size_t entry, std::size_t i, uint32_t& out) -> bool {
        const uint32_t type = u16(entry + 2);
        const std::size_t cnt = u32(entry + 4);
        const std::size_t size = type == 3 ? 2 : type == 4 ? 4 : 0;
        if (size == 0 || i >= cnt) return false;
        std::size_t base = cnt * size <= 4 ? entry + 8 : static_cast<std::size_t>(u32(entry + 8));
        std::size_t off = base + i * size;
        if (off + size > n) return false;
        out = size == 2 ? u16(off) : u32(off);
        return true;
    };

    std::size_t offsets_entry = 0, counts_entry = 0;
    for (std::size_t k = 0; k < count; ++k) {
        const std::size_t entry = ifd + 2 + k * 12;
        const uint32_t tag = u16(entry);
        if (tag == 273 || tag == 324) offsets_entry = entry;  // StripOffsets / TileOffsets
        if (tag == 279 || tag == 325) counts_entry = entry;   // StripByteCounts / TileByteCounts
    }
    if (!offsets_entry || !counts_entry) return false;
    const std::size_t pieces = u32(offsets_entry + 4);
    if (pieces == 0 || pieces != u32(counts_entry + 4)) return false;
    for (std::size_t i = 0; i < pieces; ++i) {
        uint32_t off = 0, len = 0;
        if (!value_at(offsets_entry, i, off) || !value_at(counts_entry, i, len)) return false;
        if (static_cast<std::size_t>(off) + len > n) return false;
    }
    return true;
}

}  // namespace

const char* image_format_name(ImageFormat f) {
    switch (f) {
        case ImageFormat::png: return "PNG";
        case ImageFormat::pdf: return "PDF";
        case ImageFormat::svg: return "SVG";
        case ImageFormat::tiff: return "TIFF";
        case ImageFormat::bmp: return "BMP";
        case ImageFormat::jpeg: return "JPEG";
        case ImageFormat::gif: return "GIF";
        default: return "unknown";
    }
}

const char* image_format_mime(ImageFormat f) {
    switch (f) {
        case ImageFormat::png: return "image/png";
        case ImageFormat::pdf: return "application/pdf";
        case ImageFormat::svg: return "image/svg+xml";
        case ImageFormat::tiff: return "image/tiff";
        case ImageFormat::bmp: return "image/bmp";
        case ImageFormat::jpeg: return "image/jpeg";
        case ImageFormat::gif: return "image/gif";
        default: return "";
    }
}

const char* image_format_codec(ImageFormat f) {
    switch (f) {
        case ImageFormat::png: return ".png";
        case ImageFormat::pdf: return ".pdf";
        case ImageFormat::svg: return ".svg";
        case ImageFormat::tiff: return ".tif";
        case ImageFormat::bmp: return ".bmp";
        case ImageFormat::jpeg: return ".jpg";
        case ImageFormat::gif: return ".gif";
        default: return "";
    }
}

ImageFormat format_from_codec_descriptor(const std::string& descriptor) {
    std::size_t start = 0;
    while (start <= descriptor.size()) {
        std::size_t end = descriptor.find(';', start);
        if (end == std::string::npos) end = descriptor.size();
        ImageFormat f = format_from_token(descriptor.substr(start, end - start));
        if (f != ImageFormat::none) return f;
        start = end + 1;
    }
    return ImageFormat::none;
}

int select_representation(const std::vector<std::string>& descriptors) {
    int best = -1;
    int best_priority = 1000;
    for (std::size_t i = 0; i < descriptors.size(); ++i) {
        int p = priority(format_from_codec_descriptor(descriptors[i]));
        if (p < best_priority) {
            best_priority = p;
            best = static_cast<int>(i);
        }
    }
    return best;
}

ImageFormat detect_image_format(const unsigned char* d, std::size_t n) {
    if (!d || n == 0) return ImageFormat::none;
    if (starts_with(d, n, "\x89PNG\r\n\x1a\n", 8)) return ImageFormat::png;
    if (starts_with(d, n, "%PDF-", 5)) return ImageFormat::pdf;
    if (starts_with(d, n, "II*\0", 4) || starts_with(d, n, "MM\0*", 4)) return ImageFormat::tiff;
    if (starts_with(d, n, "BM", 2) && n >= 14) return ImageFormat::bmp;
    if (starts_with(d, n, "\xFF\xD8\xFF", 3)) return ImageFormat::jpeg;
    if (starts_with(d, n, "GIF87a", 6) || starts_with(d, n, "GIF89a", 6)) return ImageFormat::gif;
    if (looks_like_svg(d, n)) return ImageFormat::svg;
    return ImageFormat::none;
}

ImageFormat validate_image(const unsigned char* d, std::size_t n, std::string& reason) {
    reason.clear();
    if (!d || n == 0) {
        reason = "empty value is not an image";
        return ImageFormat::none;
    }
    ImageFormat f = detect_image_format(d, n);
    switch (f) {
        case ImageFormat::none:
            reason = "data is not a PNG, PDF, SVG, TIFF, BMP, JPEG or GIF file";
            return ImageFormat::none;
        case ImageFormat::png: {
            // IHDR must follow the signature; IEND must close the stream.
            static const unsigned char iend[12] = {0, 0, 0, 0, 'I', 'E', 'N', 'D', 0xAE, 0x42, 0x60, 0x82};
            if (n < 8 + 25 + 12 || std::memcmp(d + 12, "IHDR", 4) != 0 || be32(d + 8) != 13 ||
                std::memcmp(d + n - 12, iend, 12) != 0) {
                reason = "truncated or malformed PNG";
                return ImageFormat::none;
            }
            return f;
        }
        case ImageFormat::pdf:
            if (!tail_contains(d, n, "%%EOF", 1024)) {
                reason = "truncated PDF (no %%EOF marker)";
                return ImageFormat::none;
            }
            return f;
        case ImageFormat::tiff: {
            if (n < 8) {
                reason = "truncated TIFF";
                return ImageFormat::none;
            }
            if (!tiff_extents_ok(d, n)) {
                reason = "truncated or malformed TIFF";
                return ImageFormat::none;
            }
            return f;
        }
        case ImageFormat::bmp: {
            uint32_t declared = le32(d + 2);
            uint32_t offset = le32(d + 10);
            if (n < 26 || declared < 26 || declared > n || offset >= declared) {
                reason = "truncated or malformed BMP";
                return ImageFormat::none;
            }
            return f;
        }
        case ImageFormat::jpeg:
            if (n < 4 || !tail_contains(d, n, "\xFF\xD9", 64)) {
                reason = "truncated JPEG (no end-of-image marker)";
                return ImageFormat::none;
            }
            return f;
        case ImageFormat::gif: {
            std::size_t e = n;
            while (e > 0 && d[e - 1] == 0) --e;  // tolerate zero padding
            if (n < 14 || e == 0 || d[e - 1] != 0x3B) {
                reason = "truncated GIF (no trailer)";
                return ImageFormat::none;
            }
            return f;
        }
        case ImageFormat::svg: {
            std::size_t e = n;
            while (e > 0 && (d[e - 1] == ' ' || d[e - 1] == '\t' || d[e - 1] == '\r' || d[e - 1] == '\n')) --e;
            if (e == 0 || d[e - 1] != '>' || !tail_contains(d, e, "svg>", 4096)) {
                // Accept a self-closing root ("<svg .../>") as well.
                if (!(e >= 2 && d[e - 1] == '>' && d[e - 2] == '/')) {
                    reason = "truncated or malformed SVG";
                    return ImageFormat::none;
                }
            }
            return f;
        }
    }
    return ImageFormat::none;
}

}  // namespace fdm
