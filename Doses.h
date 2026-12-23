#pragma once
#include <cstdint>
#include <mutex>
namespace so {
// A compound dose has many effect entries. Count distinct sources, plus
// a second instance of the same effect entry from a repeated product.
struct LiveDoses {
    std::uint32_t first{}, second{};
    const void* marker{};
    void add(std::uint32_t id, const void* effect) {
        if (!first) {first=id; marker=effect;}
        else if (id!=first || marker==effect) second=id;
    }
    bool allows(std::uint32_t id,bool stacks) const {
        return !second && (first!=id || stacks);
    }
};
// Serialize only the short gap before a player dose becomes visible.
// A query is read-only. No game pointers survive either callback.
class DoseGate {
    std::mutex lock;
    std::uint64_t deadline{},sequence{};
    std::uint32_t pending{};
    bool startedWithDose{};
public:
    void reset(){std::lock_guard guard(lock); pending=0; ++sequence;}
    template<class Apply>
    bool check(LiveDoses live,std::uint32_t id,bool stacks,std::uint64_t now,bool query,Apply apply) {
        if(!live.allows(id,stacks)) return false;
        std::uint64_t ticket{};
        {
            std::lock_guard guard(lock);
            if(pending && now<deadline && (live.first!=pending || startedWithDose)) return false;
            if(query) return true;
            pending=id; startedWithDose=live.first==id;
            ticket=++sequence; deadline=now+1500;
        }
        const bool ok=apply();
        if(!ok){std::lock_guard guard(lock); if(ticket==sequence) pending=0;}
        return ok;
    }
};
}
