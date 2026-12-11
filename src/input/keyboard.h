#pragma once
#include <vector>

#include "input/keymap.h"

namespace hollow::input {

// Press all keys in order, then release them in reverse (a chord like ctrl+win+left).
void sendChord(const std::vector<Key>& keys);

}  // namespace hollow::input
