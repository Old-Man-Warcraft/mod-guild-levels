/*
 * mod-guild-levels — guild XP / level persistence and queries.
 */

#ifndef MOD_GUILD_LEVELS_MGR_H_
#define MOD_GUILD_LEVELS_MGR_H_

#include "Define.h"
#include <cstdint>
#include <unordered_map>

class Player;

struct GuildProgressState
{
    uint64 xp = 0;
    uint8 level = 1;
    uint32 todayXp = 0;
    uint32 weekXp = 0;
    uint32 lastDailyReset = 0;
    uint32 lastWeeklyReset = 0;
};

class GuildLevelMgr
{
public:
    static GuildLevelMgr* instance();

    void EnsureProgressRow(uint32 guildId);
    void DeleteProgress(uint32 guildId);

    bool LoadProgress(uint32 guildId, GuildProgressState& out);
    void InvalidateCache(uint32 guildId);

    void AddGuildXP(uint32 guildId, uint32 amount, Player const* contributor);
    void SetGuildXp(uint32 guildId, uint64 xp);
    void SetGuildLevel(uint32 guildId, uint8 level);

    void RefreshPlayerPerks(Player* player);
    void ClearGuildPerks(Player* player);

    [[nodiscard]] static uint8 MaxGuildLevel();
    [[nodiscard]] static uint64 CumulativeXpForLevel(uint8 targetLevel);
    [[nodiscard]] static uint8 LevelFromTotalXp(uint64 xp);
    [[nodiscard]] static uint64 MaxStorableXp();

private:
    GuildLevelMgr() = default;

    [[nodiscard]] bool ApplyCalendarResets(GuildProgressState& st, uint32 dayIndex, uint32 weekIndex);
    void SaveProgress(uint32 guildId, GuildProgressState const& st);
    void UpdateTemporarySpell(Player* player, uint32 spellId, bool shouldHave);

    std::unordered_map<uint32, GuildProgressState> _cache;
};

#define sGuildLevelMgr GuildLevelMgr::instance()

#endif
