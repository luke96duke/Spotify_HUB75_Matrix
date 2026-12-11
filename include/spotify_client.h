#pragma once

namespace spotify {

struct ArtworkFrame;

void begin();
bool handleSerial(int byte);
bool receiveArtwork(ArtworkFrame& frame);

}  // namespace spotify
