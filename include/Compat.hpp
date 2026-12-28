#pragma once

// One source for every game version. GAME is 1408, 1453 or 1470.
// Beat Saber 1.45.3 and later use a rewritten beatsaber-hook, this gives its new names the ones used here.

#if GAME == 1408
#include "beatsaber-hook/shared/utils/hooking.hpp"
#include "beatsaber-hook/shared/utils/il2cpp-utils.hpp"
#else
#include "beatsaber-hook/shared/api.hpp"
#include "beatsaber-hook/shared/hooking.hpp"
#include "beatsaber-hook/shared/safeptr.hpp"
#include "beatsaber-hook/shared/stringw.hpp"
#include "beatsaber-hook/shared/types.hpp"

template <class T>
using SafePtrUnity = safe_ptr<T*, true>;
#endif

namespace Surgeon {
    inline void StartIl2cpp() {
#if GAME == 1408
        il2cpp_functions::Init();
#else
        i2c::functions::initialize();
#endif
    }

    // The object as a T, or nullptr if it is something else
    template <class T, class From>
    T* As(From* object) {
        if (!object)
            return nullptr;
#if GAME == 1408
        return il2cpp_utils::try_cast<T>(object).value_or(nullptr);
#else
        return i2c::try_cast<T*>(object);
#endif
    }
}
