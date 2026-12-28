#pragma once

// Turns channel point rewards off while the app is paused or quitting, and back on when it returns.
namespace Surgeon::Life {
    void Watch();
}
