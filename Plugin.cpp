#include <F4SE/F4SE.h>
#include <RE/Fallout.h>
#include <MinHook.h>
#include <chrono>
#include <filesystem>
#include <atomic>
#include <type_traits>
#include "Gate.h"
#include "Doses.h"

// Windows headers can define ERROR as a numeric macro, hiding REX::ERROR.
#ifdef ERROR
#  undef ERROR
#endif

namespace {
using Manager = RE::ActorEquipManager;
using Result = Manager::CanEquipResult;
using Handle = const std::uint32_t&;
using Stack = std::uint32_t;
using Object = const RE::BGSObjectInstance&;
using Slot = const RE::BGSEquipSlot*;
using CanFn = Result(*)(Manager*, RE::Actor*, Handle, Stack);
using EquipFn = bool(*)(Manager*, RE::Actor*, Object, Stack, std::uint32_t, Slot,
                         bool, bool, bool, bool, bool);
static_assert(std::is_same_v<decltype(&Manager::CanEquip),
    Result(Manager::*)(RE::Actor*, Handle, Stack)>);
static_assert(std::is_same_v<decltype(&Manager::EquipObject),
    bool(Manager::*)(RE::Actor*, Object, Stack, std::uint32_t, Slot, bool, bool, bool, bool, bool)>);
CanFn originalCan{};
EquipFn originalEquip{};
so::Gate gate;
so::DoseGate doses;
RE::BGSListForm *jet{}, *stackable{};
RE::BGSListForm *medicines{}, *waterKeys{}, *waterSources{};
std::atomic<bool> ready{false};
bool traceUse=false;
void report(const char* path, std::uint32_t id, so::Kind kind, so::State state, bool allowed) {
    REX::INFO("SO gate decision {} form {:08X} {} remaining {} threshold {} result {}",
              path,id,kind==so::Kind::food ? "food" : "drink",
              state.remaining,state.threshold,allowed ? "pass" : "deny");
}
struct Channel {
    RE::TESGlobal *threshold{}, *remaining{}, *receipt{};
    so::State read() const {
        return {int(remaining->GetValue()), int(threshold->GetValue()), int(receipt->GetValue())};
    }
} channels[2];

so::Kind identify(RE::TESForm* object) {
    if (!object || !object->Is(RE::AlchemyItem::FORM_ID)) return so::Kind::other;
    const auto* item = object->As<RE::AlchemyItem>();
    if (!item || medicines->ContainsItem(item)) return so::Kind::other;
    if (waterSources->ContainsItem(item)) return so::Kind::drink;
    bool beverage=false, chem=false, proxy=false;
    bool food=false, drink=false;
    for (std::uint32_t i=0; item->keywords && i<item->numKeywords; ++i) {
        if (!item->keywords[i]) continue;
        switch (item->keywords[i]->GetFormID()) {
        case 0xF4AE7: chem=true; break;
        case 0x249F52: proxy=true; break;
        case 0xF4AEB: return so::Kind::other;
        case 0x249F30: case 0x10C416: beverage=true; break;
        case 0x55ECC: food=true; break;
        case 0xF4AEC: case 0xF4AED: drink=true; break;
        default:
            if (!drink && !food && !beverage && waterKeys->ContainsItem(item->keywords[i])) drink=true;
            break;
        }
    }
    const auto kind=so::classify(beverage,food,drink);
    if (kind==so::Kind::other && chem && (!proxy || jet->ContainsItem(item))) return so::Kind::chem;
    return kind;
}

// Read the current actor only while processing a chem request.
so::LiveDoses liveDoses(RE::Actor* actor) {
    so::LiveDoses live;
    auto* list=actor->GetActiveEffectList();
    if (!list) return live;
    using Flag=RE::ActiveEffect::Flags;
    for(const auto& ptr:list->data) {
        const auto* effect=ptr.get();
        if (!effect || !effect->spell || !effect->effect || !(effect->elapsedSeconds>=0.0f)
            || !(effect->duration>effect->elapsedSeconds)) continue;
        if (effect->flags.any(Flag::kInactive) || effect->flags.any(Flag::kDispelled)
            || effect->flags.any(Flag::kWornOff) || effect->flags.any(Flag::kRemovedEffects)) continue;
        if (identify(effect->spell)!=so::Kind::chem) continue;
        live.add(effect->spell->GetFormID(),effect->effect);
        if (live.second) break;
    }
    return live;
}

template<class Apply>
bool checkChem(RE::Actor* actor, RE::TESForm* item, bool query, Apply apply) {
    if (channels[0].remaining->GetValue()<0) return query || apply();
    const auto live=liveDoses(actor);
    const auto id=item->GetFormID();
    using namespace std::chrono;
    const auto now=duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
    const auto allowed=doses.check(live,id,stackable->ContainsItem(item),now,query,apply);
    if(traceUse) REX::INFO("SO chem {} form {:08X} occupied {} result {}",
        query ? "CanEquip" : "EquipObject", id, live.second ? 2 : live.first ? 1 : 0, allowed);
    return allowed;
}

// A query may be speculative. Never reserve, modify inventory or report
// success for an item the game rejected.
Result canUse(Manager* mgr, RE::Actor* actor, Handle handle, Stack stack) {
    const auto result=originalCan(mgr,actor,handle,stack);
    if (result!=Result::kSuccess || !ready || !actor || !actor->IsPlayerRef()) return result;
    auto* inventory=RE::BGSInventoryInterface::GetSingleton();
    auto* entry=inventory ? inventory->RequestInventoryItem(handle) : nullptr;
    const auto kind=identify(entry ? entry->object : nullptr);
    if (kind==so::Kind::other) return result;
    if (kind==so::Kind::chem)
        return checkChem(actor,entry->object,true,[]{return true;}) ? result : Result::kNoEquipKeyword;
    const auto state=channels[static_cast<unsigned>(kind)].read();
    const bool pass=state.remaining<0 || so::eligible(state.remaining,state.threshold);
    if (traceUse) report("CanEquip",entry->object->GetFormID(),kind,state,pass);
    if (pass) return result;
    return Result::kNoEquipKeyword;
}

bool equip(Manager* mgr, RE::Actor* actor, Object obj, Stack stack, std::uint32_t count,
           Slot slot, bool queue, bool force, bool sound, bool now, bool locked) {
    auto apply=[&]{return originalEquip(mgr,actor,obj,stack,count,slot,queue,force,sound,now,locked);};
    if (!ready || !actor || !actor->IsPlayerRef()) return apply();
    const auto kind=identify(obj.object);
    if (kind==so::Kind::other) return apply();
    if (kind==so::Kind::chem) return checkChem(actor,obj.object,false,apply);
    const auto index=static_cast<unsigned>(kind);
    using namespace std::chrono;
    auto time=duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
    const auto id=traceUse ? obj.object->GetFormID() : 0u;
    so::State observed{};
    bool forwarded=false;
    const bool result=gate.attempt(kind,time,[&]{observed=channels[index].read();return observed;},
        [&]{forwarded=true;return apply();});
    if (traceUse) report("EquipObject",id,kind,observed,forwarded);
    return result;
}

void install() {
    auto* handler=RE::TESDataHandler::GetSingleton();
    if (!handler) return;
    medicines=handler->LookupForm<RE::BGSListForm>(0x822,"SO-Needs.esp");
    waterKeys=handler->LookupForm<RE::BGSListForm>(0x859,"SO-Needs.esp");
    waterSources=handler->LookupForm<RE::BGSListForm>(0x85A,"SO-Needs.esp");
    jet=handler->LookupForm<RE::BGSListForm>(0x823,"SO-Needs.esp");
    stackable=handler->LookupForm<RE::BGSListForm>(0x824,"SO-Needs.esp");
    if (!jet || !stackable || !medicines || !waterKeys || !waterSources) {
        REX::ERROR("Gate inactive. Missing classification lists in SO-Needs.esp");
        return;
    }
    auto global=[&](unsigned id) {
        return handler->LookupForm<RE::TESGlobal>(id,"SO-Needs.esp");
    };
    for (unsigned i=0;i<2;++i) {
        channels[i]={global(0x852+i),global(0x854+i),global(0x856+i)};
        if (!channels[i].threshold || !channels[i].remaining || !channels[i].receipt) {
            REX::ERROR("Gate inactive. Missing SO-Needs.esp globals for channel {}",i);
            return;
        }
    }
    REL::Relocation<EquipFn> a{RE::ID::ActorEquipManager::EquipObject};
    REL::Relocation<CanFn> b{RE::ID::ActorEquipManager::CanEquip};
    auto* first=reinterpret_cast<void*>(a.address());
    auto* second=reinterpret_cast<void*>(b.address());
    auto status=MH_Initialize();
    if (status!=MH_OK && status!=MH_ERROR_ALREADY_INITIALIZED) {
        REX::ERROR("Gate inactive. MinHook init failed {}",int(status));
        return;
    }
    if (MH_CreateHook(first,reinterpret_cast<void*>(&equip),reinterpret_cast<void**>(&originalEquip))!=MH_OK) {
        REX::ERROR("Gate inactive. EquipObject hook creation failed");
        return;
    }
    if (MH_CreateHook(second,reinterpret_cast<void*>(&canUse),reinterpret_cast<void**>(&originalCan))!=MH_OK) {
        MH_RemoveHook(first);
        REX::ERROR("Gate inactive. CanEquip hook creation failed");
        return;
    }
    if (MH_EnableHook(first)!=MH_OK || MH_EnableHook(second)!=MH_OK) {
        // Keep callbacks resident and forwarding while ready is false.
        MH_DisableHook(first);
        MH_DisableHook(second);
        REX::ERROR("Gate inactive. Hook activation failed");
        return;
    }
    std::error_code ec;
    traceUse=std::filesystem::is_regular_file("Data/F4SE/Plugins/SOConsumptionGate.trace",ec);
    ready=true;
    if (traceUse) REX::INFO("SO gate decision tracing enabled");
    REX::INFO("Consumption gate active. CanEquip and EquipObject installed");
}

void message(F4SE::MessagingInterface::Message* msg) {
    using M=F4SE::MessagingInterface;
    if (!msg) return;
    if (msg->type==M::kGameDataReady && msg->data && !ready) install();
    if (msg->type==M::kPreLoadGame || msg->type==M::kNewGame) {gate.reset(); doses.reset();}
}
}
F4SE_PLUGIN_LOAD(const F4SE::LoadInterface* f4se) {
    if (!f4se || f4se->IsEditor() || f4se->RuntimeVersion()!=F4SE::RUNTIME_1_11_240) return false;
    F4SE::Init(f4se);
    auto* messages=F4SE::GetMessagingInterface();
    return messages && messages->RegisterListener(message);
}
