// The CD stream's constants, shared with its users; the header's name is ours, not the original's (unconfirmed:
// the DWARF has no declaration of the CdStream functions in a header).
#pragma once

// names ours, not the original's (unconfirmed)
#define CDSTREAM_SECTOR_SIZE 2048  // the unit of a stream position and size (and of the image files' sizes)
// a stream position holds the image in its top 8 bits and the sector in the rest
#define CDSTREAM_IMAGE_SHIFT 24
#define CDSTREAM_SECTOR_MASK 0xffffff
// CdStreamGetStatus's codes, besides 0 (idle)
#define CDSTREAM_STATUS_READING 255
#define CDSTREAM_STATUS_QUEUED 250
#define CDSTREAM_STATUS_READ_ERROR 254
