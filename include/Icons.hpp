#pragma once

#include <span>

#include "Ui.hpp"

namespace Surgeon::Ui {
    // The PNG file of an icon. The pictures are Beat Surgeon's own, by PhoenixBlaze0.
    std::span<unsigned char const> Picture(Icon icon, bool on);
}
