// Remote (stream) mode: shows the newest FRAME received from the backend
// (panel.v1, backend/PROTOCOL.md §3). The session (src/remote/session.cpp) validates
// frames and switches modes; this file only holds and draws the picture.
#pragma once
#include <stdint.h>

namespace remotemode {
// rgb = WIDTH*HEIGHT*3 bytes, logical row-major, (0,0) top-left.
void setFrame(const uint8_t *rgb);
const uint8_t *frame();
} // namespace remotemode
