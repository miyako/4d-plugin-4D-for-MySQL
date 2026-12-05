// Image-format logic for MySQL_AddPictureParameter / MySQL_GetPictureField.
//
// Pure functions with no 4D SDK dependency:
//   * map a 4D picture codec descriptor (the semicolon-delimited identifier
//     list returned by PA_GetPictureData, e.g. ".png;image/png;public.png")
//     to one of the supported formats;
//   * choose a representation by the fixed priority
//     PNG > PDF > SVG > TIFF > BMP > JPEG > GIF (PNG export otherwise);
//   * detect a format from file bytes and reject malformed/truncated data.
//
// The database value is always exactly one ordinary image file: no prefix,
// envelope or 4D-specific container.
#ifndef FOURD_MYSQL_PICTURE_CODEC_H
#define FOURD_MYSQL_PICTURE_CODEC_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace fdm {

enum class ImageFormat { none, png, pdf, svg, tiff, bmp, jpeg, gif };

const char* image_format_name(ImageFormat f);
const char* image_format_mime(ImageFormat f);
// 4D codec identifier passed to PICTURE TO BLOB / CONVERT PICTURE.
const char* image_format_codec(ImageFormat f);

// Recognises a 4D codec descriptor. Unknown formats (EMF, PICT, ...) -> none.
ImageFormat format_from_codec_descriptor(const std::string& descriptor);

// Given the descriptors of the representations embedded in a picture (in
// 4D's 1-based order), returns the 0-based index of the representation to
// store, or -1 when none of the seven preferred formats is present (the
// caller must then export PNG).
int select_representation(const std::vector<std::string>& descriptors);

// Detects the format of an image file from its signature. Returns none for
// unrecognised data. Does not validate completeness.
ImageFormat detect_image_format(const unsigned char* data, std::size_t length);

// Signature detection plus a structural check that rejects truncated or
// malformed files. On failure returns none and sets `reason`.
ImageFormat validate_image(const unsigned char* data, std::size_t length, std::string& reason);

}  // namespace fdm

#endif
