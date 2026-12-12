#pragma once

namespace hollow::input {

enum class Button { Left, Right, Middle };

// Absolute move in virtual-desktop pixels (works on any monitor).
void moveAbs(int x, int y);
void buttonDown(Button b);
void buttonUp(Button b);
void scroll(int delta);  // positive = up, 120 per notch

}  // namespace hollow::input
