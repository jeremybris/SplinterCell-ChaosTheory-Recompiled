#pragma once
// The game's own functions, native or script, by name.
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>

#include "core/log.h"
#include "xdk/hle.h"

namespace script {

using namespace kernel;

struct Vector {
    float x, y, z;
};

inline uint32_t Name(const char* text) {  // its place in the engine's list of names, 0 if it has none
    static std::map<std::string, uint32_t> known;
    const uint32_t names = R32(0x5CD588), count = R32(0x5CD58C);
    auto is = [&](uint32_t i) { return i < count && R32(names + 4 * i) && !std::strcmp(&G<char>(R32(names + 4 * i) + 0xC), text); };
    uint32_t& i = known[text];
    if (!is(i)) {
        for (i = 0; i < count && !is(i);) i++;
        if (i == count) i = 0;
    }
    return i;
}

// arguments, as the script's compiler writes them
struct Parms {
    std::string code;
    Parms& Put(uint8_t op, const void* data, size_t n) {
        code += char(op);
        code.append(static_cast<const char*>(data), n);
        return *this;
    }
    Parms& Int(int32_t v) { return Put(0x1D, &v, 4); }
    Parms& Float(float v) { return Put(0x1E, &v, 4); }
    Parms& Byte(uint8_t v) { return Put(0x24, &v, 1); }
    Parms& Bool(bool v) { return Put(v ? 0x27 : 0x28, nullptr, 0); }
    Parms& Object(uint32_t v) { return Put(0x20, &v, 4); }
    Parms& Id(const char* v) { const uint32_t i = Name(v); return Put(0x21, &i, 4); }
    Parms& Vec(Vector v) { return Put(0x23, &v, 12); }
    Parms& Str(const char* v) { return Put(0x1F, v, std::strlen(v) + 1); }
    Parms& Skip() { return Put(0x0B, nullptr, 0); }  // an optional one
};

struct Result {
    uint8_t bytes[64];
    template <class T> T At(size_t offset = 0) const {
        T v;
        std::memcpy(&v, bytes + offset, sizeof(v));
        return v;
    }
};

inline Result Call(X86Context& ctx, uint32_t object, const char* function, const Parms& args = {}) {
    Result r{};
    const uint32_t id = Name(function);
    if (!object || !id) return r;
    const X86Context kept = ctx;
    ctx.ecx = object;
    const uint32_t f = CallGuest(ctx, 0x393E5, {id, 0});
    if (f) {
        ctx.esp = (kept.esp - 0x200) & ~0xFu;
        const uint32_t frame = ctx.esp + 0x20, result = ctx.esp + 0x40, code = ctx.esp + 0x80;
        std::memset(&G<uint8_t>(result), 0, 64);
        std::string c = args.code + '\x16';
        c.append(8, '\x0B');
        std::memcpy(&G<uint8_t>(code), c.data(), std::min<size_t>(c.size(), 0x170));
        const uint32_t fields[] = {0x486528, f, object, code, result};
        for (uint32_t i = 0; i < 5; i++) W32(frame + 4 * i, fields[i]);
        ctx.ecx = object;
        CallGuest(ctx, 0x454E8, {frame, result, f});
        std::memcpy(r.bytes, &G<uint8_t>(result), 64);
    } else {
        LOGR("script: no function %s", function);
    }
    ctx = kept;
    return r;
}

inline bool InState(uint32_t object, const char* state) {
    const uint32_t frame = R32(object + 0xC), node = frame ? R32(frame + 0x1C) : 0;
    return node && R32(node + 0x20) == Name(state);
}

inline void GotoState(X86Context& ctx, uint32_t object, const char* state) {
    const X86Context kept = ctx;
    ctx.ecx = object;
    CallGuest(ctx, R32(R32(object) + 0x30), {Name(state), 0});
    ctx = kept;
}

}  // namespace script
