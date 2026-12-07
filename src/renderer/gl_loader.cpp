#include "renderer/gl_loader.h"

#define MMORPGOLF_DEFINE_GL_FUNCTION(type, name) type mmorpgolf_##name = nullptr;
MMORPGOLF_GL_FUNCTIONS(MMORPGOLF_DEFINE_GL_FUNCTION)
#undef MMORPGOLF_DEFINE_GL_FUNCTION

namespace {
template <typename function>
bool load_function(function& target, const char* name) {
    target = reinterpret_cast<function>(SDL_GL_GetProcAddress(name));
    if (target == nullptr) {
        SDL_Log("Missing GL function: %s", name);
        return false;
    }
    return true;
}
}

bool load_gl_functions() {
    bool ok = true;
#define MMORPGOLF_LOAD_GL_FUNCTION(type, name) ok = load_function(mmorpgolf_##name, #name) && ok;
    MMORPGOLF_GL_FUNCTIONS(MMORPGOLF_LOAD_GL_FUNCTION)
#undef MMORPGOLF_LOAD_GL_FUNCTION
    return ok;
}
