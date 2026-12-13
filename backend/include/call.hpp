#pragma once

#include "tasks.hpp"

namespace tasks {

bool ended(const State& state, uint64_t* result = nullptr);
bool signal(const State& state, size_t field, uint32_t value);
bool close(State& state);
#if defined(__arm64__)
bool sendArm(State& state, Call& data);
#endif

__attribute__((always_inline)) inline bool child(uintptr_t owner, uintptr_t child, uintptr_t offset) {
    auto list = *reinterpret_cast<const uintptr_t*>(owner + offset);

    if (!list)
        return false;

    auto start = *reinterpret_cast<const uintptr_t*>(list);
    auto end = *reinterpret_cast<const uintptr_t*>(list + 8);

    if (!start || end < start || end - start > 0x200000 || (end - start) % 16)
        return false;

    for (auto at = start; at < end; at += 16) {
        if (*reinterpret_cast<const uintptr_t*>(at) == child)
            return true;
    }

    return false;
}

__attribute__((always_inline)) inline void run(Call* data) {
    if (__atomic_load_n(&data->cancel, __ATOMIC_ACQUIRE))
        return;

    auto check = reinterpret_cast<bool (*)(uintptr_t)>(data->check);
    data->locked = check(data->game);

    if (!data->locked)
        return;

    if (data->print) {
        auto print = reinterpret_cast<void (*)(int, const char*, ...)>(data->print);
        print(data->type, data->format, reinterpret_cast<const char*>(data->text));
        data->ok = 1;

        return;
    }

    if (!data->hit)
        return;

    if (!child(data->inst, data->players, data->children))
        return;

    auto player = *reinterpret_cast<const uintptr_t*>(data->players + data->localPlayer);

    if (!player || player != data->player)
        return;

    auto mouse = *reinterpret_cast<const uintptr_t*>(player + data->mouseAt);

    if (!mouse || mouse + data->mouseOff != data->mouse)
        return;

    if (data->set) {
        auto character = *reinterpret_cast<const uintptr_t*>(player + data->model);

        if (!character || character != data->character)
            return;

        if (!child(character, data->root, data->children))
            return;

        auto owner = character;

        for (int i = 0; owner && owner != data->inst && i < 128; ++i)
            owner = *reinterpret_cast<const uintptr_t*>(owner + data->parent);

        if (owner != data->inst)
            return;
    }

    auto hit = reinterpret_cast<Frame (*)(uintptr_t)>(data->hit);
    auto frame = hit(data->mouse);
    frame.value[10] += data->height;

    for (int i = 9; i < 12; ++i) {
        if (!__builtin_isfinite(frame.value[i]))
            return;
    }

    if (__atomic_load_n(&data->cancel, __ATOMIC_ACQUIRE))
        return;

    if (data->set) {
        for (int i = 9; i < 12; ++i)
            data->frame.value[i] = frame.value[i];

        auto set = reinterpret_cast<void (*)(uintptr_t, Frame)>(data->set);
        set(data->part, data->frame);
    } else {
        data->frame = frame;
    }

    data->ok = 1;
}

__attribute__((always_inline)) inline void copy(Function* out, const Function* src) {
    out->data = src->data;
    out->spare[0] = out->spare[1] = 0;

    if (out->data)
        __atomic_fetch_add(&out->data->refs, 1, __ATOMIC_ACQ_REL);
}

__attribute__((always_inline)) inline void move(Function* out, Function* src) {
    out->data = src->data;
    out->spare[0] = out->spare[1] = 0;
    src->data = nullptr;
}

__attribute__((always_inline)) inline Call* drop(Function* fn) {
    auto data = fn->data;
    fn->data = nullptr;

    if (data && __atomic_fetch_sub(&data->refs, 1, __ATOMIC_ACQ_REL) == 1)
        return data;

    return nullptr;
}

}
