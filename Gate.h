#pragma once
#include <algorithm>
#include <cstdint>
#include <mutex>

namespace so {
enum class Kind { food, drink, other, chem };

constexpr Kind classify(bool alcoholOrCola, bool food, bool drink) {
    return alcoholOrCola ? Kind::drink : food ? Kind::food :
           drink ? Kind::drink : Kind::other;
}
constexpr bool eligible(int remaining, int threshold) {
    return remaining >= 0 && remaining <= std::clamp(threshold, 0, 100);
}

// One reservation per channel. Never hold a lock across an engine call.
// A successful fill advances the Papyrus receipt. Time out a missed event
// so a quest item or a cancelled animation cannot leave a permanent lock.
class Gate {
    struct Slot { unsigned long long expires{}; int receipt{}; std::uint64_t token{}; };
    Slot slots[2]{};
    std::mutex lock;
    std::uint64_t sequence{};
public:
    void reset() {
        std::lock_guard guard(lock);
        for (auto& slot : slots) slot = {};
    }
    template<class Read, class Equip>
    bool attempt(Kind kind, unsigned long long nowMs, Read read, Equip equip) {
        if (kind != Kind::food && kind != Kind::drink) return equip();
        auto& slot = slots[static_cast<int>(kind)];
        std::uint64_t ticket{};
        {
            std::lock_guard guard(lock);
            const auto [remaining, threshold, receipt] = read();
            if (remaining < 0) slot = {}; // Survival disabled
            else {
                if (!eligible(remaining, threshold)) return false;
                if (slot.expires > nowMs && slot.receipt == receipt) return false;
                ticket = ++sequence;
                slot = {nowMs + 5000, receipt, ticket};
            }
        }
        const bool result = equip();
        if (!result && ticket) {
            std::lock_guard guard(lock);
            if (slot.token == ticket) slot = {};
        }
        return result;
    }
};
struct State { int remaining, threshold, receipt; };
}
