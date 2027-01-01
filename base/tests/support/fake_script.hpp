#pragma once

#include "game.hpp"

#include "core/script_slot.hpp"
#include "ol/script.hpp"

#include <cstring>

/*
 * The game's main script, for what has to belong to it:
 *
 *     fake::MainScript::use();
 */

namespace ol::fake {

class MainScript {
  public:
    static constexpr uint32_t number = 52;

    static void use() {
        const void *const functions = &scriptClass_;
        std::memcpy(script_, &functions, sizeof functions);
        script_[0x34c] = 2;
        std::memcpy(script_ + 0x350, &number, sizeof number);
        std::memcpy(script_ + 0x380, &list_, sizeof list_);
        std::memset(variables_, 0, sizeof variables_);
        test::put(addresses::objectNumber, running);
        test::put(addresses::scriptThreads, &list_);
        test::put(addresses::scriptThreadClass, &scriptClass_);
        test::put(addresses::scriptContextClass, &contextClass_);
        test::put(values::scriptVariable, sizeof(uintptr_t));
        threadEnd = [] { return reinterpret_cast<uintptr_t>(&variables_[1]); };
    }

  private:
    static void running(uint32_t *out) {
        *out = 0;
        if (const uintptr_t context = variables_[0]; context != 0) {
            uintptr_t script = 0;
            std::memcpy(&script, reinterpret_cast<const uint8_t *>(context) + 8, sizeof script);
            std::memcpy(out, reinterpret_cast<const uint8_t *>(script) + 0x350, sizeof *out);
        }
    }

    static inline uintptr_t variables_[2];
    alignas(8) static inline uint8_t script_[0x400];
    static inline const void *scripts_[16] = {script_};
    static inline const void *list_ = scripts_;
    static inline uint8_t scriptClass_;
    static inline uint8_t contextClass_;
};

} // namespace ol::fake
