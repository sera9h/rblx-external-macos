#if !defined(__x86_64__)
#else

#include "dm.hpp"
#include "remote.hpp"
#include "sigs-x86.hpp"

#include <cstring>
#include <chrono>
#include <mach/machine.h>
#include <thread>

namespace remote::monitor {

Session::Session(Config cfg) : cfg(std::move(cfg)) {}

Session::~Session() {
    remove();
    if (ring && target.task != MACH_PORT_NULL) {
        if (!core::dead(target.task))
            memory::deallocate(ring, structs::RingTotalBytes);
        ring = 0;
    }
    memory::use(nullptr);
    if (target.task != MACH_PORT_NULL) {
        mach_port_deallocate(mach_task_self(), target.task);
        target.task = MACH_PORT_NULL;
    }
}

bool Session::install() {
    const auto stub = target::stub();
    if (stub.code.empty())
        return false;

    uintptr_t filter = 0;
    std::string filterType;
    if (!cfg.filter.empty()) {
        const auto game = gov::game(memory::base());
        filter = instance::findFirstChild(game, cfg.filter);
        if (!filter)
            filter = instance::findFirstChild(cfg.filter);
        if (!filter) {
            return false;
        }
        filterType = instance::className(filter);
    }

    const auto types = target::types(memory::base());

    struct HookSpec {
        structs::HookRole role;
        uintptr_t slot;
        uintptr_t method;
        const std::array<uint8_t, 16>* sig;
        bool vtable;
        uintptr_t desc;
        uintptr_t success;
        uintptr_t error;
        bool enabled;
    };

    auto add = [&](const HookSpec& spec) -> bool {
        const uintptr_t slotPtr = memory::base() + spec.slot;
        const uintptr_t expected = memory::base() + spec.method;
        structs::HookContext ctx{};
        ctx.original = expected;
        ctx.active = 0;
        ctx.filter = filter;
        ctx.offset = stub.offset;
        ctx.role = (uint32_t)spec.role;
        ctx.returns = cfg.returns ? 1u : 0u;
        ctx.ring = ring;
        ctx.desc = spec.desc ? memory::base() + spec.desc : 0;
        ctx.success = spec.success ? memory::base() + spec.success : 0;
        ctx.error = spec.error ? memory::base() + spec.error : 0;
        ctx.free = memory::base() + Offsets::Alloc::Deallocate;
        ctx.textStart = memory::base() + Offsets::Reflection::TextStart;
        ctx.textEnd = memory::base() + Offsets::Reflection::TextEnd;
        ctx.toString = Offsets::Reflection::ToStringMember;
        ctx.types = types;
        ctx.stringFlag = Offsets::Misc::StringFlag;
        ctx.stringLength = Offsets::Misc::StringLength;
        ctx.classDesc = Offsets::Instance::ClassDescriptor;
        ctx.className = Offsets::Instance::ClassName;
        ctx.nameContainer = Offsets::Instance::NameContainer;
        ctx.name = Offsets::Instance::Name;
        ctx.parent = Offsets::Instance::Parent;

        core::Hook mh;
        if (!mh.install(target.task, slotPtr, expected, spec.sig->data(), spec.sig->size(), spec.vtable, stub.code, structs::ContextMarker, &ctx, sizeof(ctx), offsetof(structs::HookContext, active))) {
            const uintptr_t live = memory::read<uintptr_t>(slotPtr);
            if (!live)
                return false;

            std::array<uint8_t, 16> dynamicSig{};
            if (!memory::read(target.task, live, dynamicSig.data(), dynamicSig.size()))
                return false;

            ctx.original = live;
            if (!mh.install(target.task, slotPtr, live, dynamicSig.data(), dynamicSig.size(), spec.vtable, stub.code, structs::ContextMarker, &ctx, sizeof(ctx), offsetof(structs::HookContext, active)))
                return false;
        }

        hooks.push_back(std::move(mh));
        return true;
    };

    const bool allowEvent = filterType.empty() || filterType == "RemoteEvent";
    const bool allowUnreliable = filterType.empty() || filterType == "UnreliableRemoteEvent";
    const bool allowFunction = filterType.empty() || filterType == "RemoteFunction";

    const HookSpec specs[] = {
        {structs::HookRole::EventFire, Offsets::RemoteSlots::EventFire, Offsets::RemoteMethods::EventFireServer, &Sigs::EventFire, true, 0, 0, 0, cfg.fire && allowEvent},
        {structs::HookRole::EventIn, Offsets::RemoteSlots::EventDispatch, Offsets::RemoteMethods::EventDispatch, &Sigs::EventDispatch, true, Offsets::RemoteEvents::OnClientEvent, 0, 0, cfg.eventIn && allowEvent},
        {structs::HookRole::UnreliableFire, Offsets::RemoteSlots::UnreliableFire, Offsets::RemoteMethods::UnreliableFireServer, &Sigs::UnreliableFire, true, 0, 0, 0, cfg.unreliableFire && allowUnreliable},
        {structs::HookRole::UnreliableIn, Offsets::RemoteSlots::UnreliableDispatch, Offsets::RemoteMethods::UnreliableDispatch, &Sigs::UnreliableDispatch, true, Offsets::RemoteEvents::UnreliableOnClientEvent, 0, 0, cfg.unreliableIn && allowUnreliable},
        {structs::HookRole::FunctionInvoke, Offsets::RemoteSlots::InvokeServerDesc, Offsets::RemoteMethods::InvokeServer, &Sigs::InvokeServer, false, 0, 0, 0, cfg.invoke && allowFunction},
        {structs::HookRole::FunctionIn, Offsets::RemoteSlots::FunctionDispatch, Offsets::RemoteMethods::FunctionDispatch, &Sigs::FunctionDispatch, true, cfg.functionIn ? static_cast<uintptr_t>(Offsets::RemoteEvents::OnInvokeClient) : uintptr_t{0}, Offsets::RemoteEvents::OnInvokeSuccess, Offsets::RemoteEvents::OnInvokeError, (cfg.functionIn || (cfg.invoke && cfg.returns)) && allowFunction}
    };

    for (const auto& spec : specs) {
        if (!spec.enabled)
            continue;
        add(spec);
    }

    if (hooks.empty())
        return false;

    return true;
}

void Session::remove() {
    for (auto it = hooks.rbegin(); it != hooks.rend(); ++it) {
        it->remove(target.task);
    }
    hooks.clear();
}

bool Session::slice(uint64_t start, size_t len, std::vector<uint8_t>& out) {
    out.resize(len);
    const uintptr_t dataBase = ring + structs::RingHeaderBytes;
    const size_t mask = structs::RingCapacity - 1;
    const size_t offset = (size_t)(start & mask);
    const size_t first = std::min(len, structs::RingCapacity - offset);

    if (!memory::read(target.task, dataBase + offset, out.data(), first))
        return false;

    if (first < len && !memory::read(target.task, dataBase, out.data() + first, len - first))
        return false;
    return true;
}

size_t Session::drain(format::Writer& writer) {
    structs::RingHeader hdr{};
    if (!memory::read(target.task, ring, &hdr, sizeof(hdr)))
        return 0;

    if (hdr.writePos <= readPos)
        return 0;

    const uint64_t avail = hdr.writePos - readPos;
    if (avail > structs::RingCapacity) {
        readPos = hdr.writePos;
        memory::write(ring + offsetof(structs::RingHeader, readPos), &readPos, sizeof(readPos));
        return 0;
    }

    std::vector<uint8_t> chunk;
    if (!slice(readPos, (size_t)avail, chunk))
        return 0;

    readPos = hdr.writePos;
    memory::write(ring + offsetof(structs::RingHeader, readPos), &readPos, sizeof(readPos));

    size_t offset = 0, count = 0;
    while (offset + sizeof(structs::EventRecordHeader) <= chunk.size()) {
        structs::EventRecordHeader rec{};
        std::memcpy(&rec, chunk.data() + offset, sizeof(rec));
        if (rec.magic != structs::RecordMagic || rec.recordBytes < sizeof(structs::EventRecordHeader) || offset + rec.recordBytes > chunk.size())
            break;

        decode::Event ev;
        if (decode::parse(chunk.data() + offset, rec.recordBytes, ev)) {
            auto event = writer.event(ev, cfg.format);
            if (cfg.event)
                cfg.event(std::move(event));
            ++count;
        }
        offset += rec.recordBytes;
    }

    return count;
}

int Session::run(const std::function<bool()>& stop) {
    target.pid = cfg.pid;
    if (!memory::inspect(target.pid, target.task, target.base, target.arch))
        return 1;
    memory::use(&target);

    if (target.arch != CPU_TYPE_X86_64)
        return 1;

    ring = memory::allocate(structs::RingTotalBytes);
    if (!ring)
        return 1;

    structs::RingHeader init{};
    init.capacity = structs::RingCapacity;
    if (!memory::write(ring, &init, sizeof(init)))
        return 1;

    if (!install()) {
        remove();
        return 1;
    }

    format::Enums enums(memory::base());
    format::Writer writer(memory::base(), enums);

    while (!stop()) {
        if (drain(writer) == 0) {
            if (core::dead(target.task))
                break;

            std::this_thread::sleep_for(std::chrono::milliseconds(3));
        }
    }

    remove();
    if (!core::dead(target.task))
        drain(writer);
    return 0;
}

Capture::~Capture() {
    stop();
}

bool Capture::start(Config cfg) {
    std::lock_guard hold(lock);
    if (active)
        return false;

    if (thread.joinable())
        thread.join();

    events.clear();
    stopFlag = false;
    active = true;
    cfg.event = [this](format::Event event) {
        std::lock_guard hold(lock);
        if (events.size() == 256)
            events.pop_front();
        events.push_back(std::move(event));
    };

    thread = std::thread([this, cfg = std::move(cfg)]() mutable {
        Session session(std::move(cfg));
        session.run([this] { return stopFlag.load(); });
        active = false;
    });
    return true;
}

void Capture::stop() {
    stopFlag = true;
    std::thread join;
    {
        std::lock_guard hold(lock);
        if (thread.joinable())
            join = std::move(thread);
    }

    if (join.joinable())
        join.join();
    active = false;
}

bool Capture::running() const {
    return active.load();
}

std::vector<format::Event> Capture::take() {
    std::lock_guard hold(lock);
    std::vector<format::Event> out(events.begin(), events.end());
    events.clear();
    return out;
}

}

#endif
