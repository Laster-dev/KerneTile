#pragma once

#include <algorithm>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace ktui {

// ==============================================================================
// Flutter 对齐的 GestureArena (手势竞技场)
// 彻底替代手写隧道标记，使点击、长按、垂直/水平拖拽、捏合缩放等手势按统一仲裁规则竞争胜出。
// ==============================================================================
enum class GestureDisposition : uint8_t {
    Accepted = 0,
    Rejected = 1
};

class GestureArenaMember {
public:
    virtual ~GestureArenaMember() = default;
    virtual void accept_gesture(uint32_t pointer) = 0;
    virtual void reject_gesture(uint32_t pointer) = 0;
};

class GestureArenaManager;

class GestureArenaEntry {
public:
    GestureArenaEntry() = default;
    GestureArenaEntry(GestureArenaManager* arena, uint32_t pointer, GestureArenaMember* member) noexcept
        : m_arena(arena), m_pointer(pointer), m_member(member) {}

    void resolve(GestureDisposition disposition);

    [[nodiscard]] bool valid() const noexcept {
        return m_arena != nullptr && m_member != nullptr;
    }

    void invalidate() noexcept {
        m_arena = nullptr;
        m_member = nullptr;
    }

private:
    GestureArenaManager* m_arena{nullptr};
    uint32_t m_pointer{0};
    GestureArenaMember* m_member{nullptr};
};

class GestureArenaManager {
public:
    GestureArenaManager() = default;

    GestureArenaEntry add(uint32_t pointer, GestureArenaMember* member) {
        if (!member) return {};
        auto& state = m_arenas[pointer];
        // 若同 pointer 之前遗留旧场次，清理后创建
        if (state.is_held && state.has_pending_sweep && state.members.empty()) {
            state = ArenaState{};
        }
        if (std::find(state.members.begin(), state.members.end(), member) == state.members.end()) {
            state.members.push_back(member);
        }
        return GestureArenaEntry(this, pointer, member);
    }

    void close(uint32_t pointer) {
        auto it = m_arenas.find(pointer);
        if (it == m_arenas.end()) return;
        it->second.is_open = false;
        try_to_resolve_arena(pointer);
    }

    void sweep(uint32_t pointer) {
        auto it = m_arenas.find(pointer);
        if (it == m_arenas.end()) return;
        if (it->second.is_held) {
            it->second.has_pending_sweep = true;
            return;
        }
        if (!it->second.members.empty()) {
            GestureArenaMember* winner = it->second.members.front();
            std::vector<GestureArenaMember*> losers;
            for (size_t i = 1; i < it->second.members.size(); ++i) {
                losers.push_back(it->second.members[i]);
            }
            m_arenas.erase(it);
            for (GestureArenaMember* loser : losers) {
                if (loser) loser->reject_gesture(pointer);
            }
            if (winner) winner->accept_gesture(pointer);
        } else {
            m_arenas.erase(it);
        }
    }

    void hold(uint32_t pointer) {
        auto it = m_arenas.find(pointer);
        if (it == m_arenas.end()) return;
        it->second.is_held = true;
    }

    void release(uint32_t pointer) {
        auto it = m_arenas.find(pointer);
        if (it == m_arenas.end()) return;
        it->second.is_held = false;
        if (it->second.has_pending_sweep) {
            sweep(pointer);
        }
    }

    // 某个已销毁的成员从所有竞技场安全注销（防止悬垂指针）
    void forget_member(GestureArenaMember* member) {
        if (!member) return;
        for (auto it = m_arenas.begin(); it != m_arenas.end(); ) {
            auto& members = it->second.members;
            members.erase(std::remove(members.begin(), members.end(), member), members.end());
            if (it->second.eager_winner == member) {
                it->second.eager_winner = nullptr;
            }
            if (members.empty()) {
                it = m_arenas.erase(it);
            } else {
                ++it;
            }
        }
    }

    void resolve(uint32_t pointer, GestureArenaMember* member, GestureDisposition disposition) {
        auto it = m_arenas.find(pointer);
        if (it == m_arenas.end()) return;
        ArenaState& state = it->second;
        auto mit = std::find(state.members.begin(), state.members.end(), member);
        if (mit == state.members.end()) return;

        if (disposition == GestureDisposition::Rejected) {
            state.members.erase(mit);
            if (state.eager_winner == member) {
                state.eager_winner = nullptr;
            }
            member->reject_gesture(pointer);
            try_to_resolve_arena(pointer);
            return;
        }

        // GestureDisposition::Accepted
        if (state.is_open) {
            if (!state.eager_winner) {
                state.eager_winner = member;
            }
            return;
        }

        resolve_in_favor_of(pointer, member);
    }

    void clear() {
        m_arenas.clear();
    }

private:
    struct ArenaState {
        std::vector<GestureArenaMember*> members;
        GestureArenaMember* eager_winner{nullptr};
        bool is_open{true};
        bool is_held{false};
        bool has_pending_sweep{false};
    };

    void resolve_in_favor_of(uint32_t pointer, GestureArenaMember* winner) {
        auto it = m_arenas.find(pointer);
        if (it == m_arenas.end()) return;
        std::vector<GestureArenaMember*> losers;
        for (GestureArenaMember* m : it->second.members) {
            if (m != winner) {
                losers.push_back(m);
            }
        }
        m_arenas.erase(it);
        for (GestureArenaMember* loser : losers) {
            if (loser) loser->reject_gesture(pointer);
        }
        if (winner) {
            winner->accept_gesture(pointer);
        }
    }

    void try_to_resolve_arena(uint32_t pointer) {
        auto it = m_arenas.find(pointer);
        if (it == m_arenas.end()) return;
        ArenaState& state = it->second;
        if (state.is_open) return;

        if (state.members.size() == 1) {
            GestureArenaMember* winner = state.members.front();
            m_arenas.erase(it);
            if (winner) {
                winner->accept_gesture(pointer);
            }
        } else if (state.members.empty()) {
            m_arenas.erase(it);
        } else if (state.eager_winner != nullptr) {
            GestureArenaMember* winner = state.eager_winner;
            resolve_in_favor_of(pointer, winner);
        }
    }

    std::unordered_map<uint32_t, ArenaState> m_arenas;
};

inline void GestureArenaEntry::resolve(GestureDisposition disposition) {
    if (m_arena && m_member) {
        GestureArenaManager* arena = m_arena;
        GestureArenaMember* member = m_member;
        uint32_t ptr = m_pointer;
        invalidate();
        arena->resolve(ptr, member, disposition);
    }
}

} // namespace ktui
