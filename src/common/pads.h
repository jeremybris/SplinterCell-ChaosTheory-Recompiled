#pragma once

// START on a controller other than the first, which the campaign has join and leave. The game itself may not have that
// controller open: it misses one that is plugged in while it loads.
namespace pads {
int TakeStart();       // the port that pressed it since the last call, 0 none
void Claim(int port);  // the game is not given that port's START, 0 for none
bool Connected(int port);
}  // namespace pads
