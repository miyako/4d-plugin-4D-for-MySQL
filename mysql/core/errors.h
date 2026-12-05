// Plugin-level error codes reported through MySQL_ErrorCode.
//
// Connector/C and server errors keep their own positive numbers (client
// errors 2000-2999, server errors 1000-1999 and above). Errors raised by the
// plugin itself use negative numbers so they can never collide with them.
// 0 means the last operation on the connection succeeded.
#ifndef FOURD_MYSQL_ERRORS_H
#define FOURD_MYSQL_ERRORS_H

#include <cstdint>

namespace fdm {

enum PluginError : int32_t {
    kNoError = 0,
    kErrInvalidConnection = -1,   // connID is not an open connection
    kErrInvalidSelect = -2,       // reserved (an invalid selectID has no connection to report on)
    kErrFieldIndex = -3,          // fieldIndex outside 0..FieldCount-1
    kErrNoCurrentRow = -4,        // getter called before MySQL_NextRow or after the last row
    kErrNullValue = -5,           // the field is SQL NULL; the getter returned the type's empty value
    kErrConversion = -6,          // the field value is not a number
    kErrOverflow = -7,            // the field value is outside the Integer/Longint/Real range
    kErrInvalidDateTime = -8,     // the field value is not a date/time of the requested kind
    kErrPictureFormat = -9,       // stored bytes are empty, malformed, or not a supported image file
    kErrPictureExtraction = -10,  // the 4D Picture could not be encoded to an image file
    kErrInvalidKey = -11,         // empty parameter key
    kErrValueTooLarge = -12,      // value exceeds what the 4D SDK can transfer (2 GiB - 1)
    kErrInternal = -13,           // allocation or unexpected internal failure
    kErrParameterRange = -14,     // Integer parameter outside -32768..32767
};

}  // namespace fdm

#endif
