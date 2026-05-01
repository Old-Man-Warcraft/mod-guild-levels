/*
 * mod-guild-levels — Cataclysm-inspired perk gates (by guild level).
 */

#ifndef MOD_GUILD_LEVELS_PERKS_H_
#define MOD_GUILD_LEVELS_PERKS_H_

#include "Define.h"

namespace GuildPerks
{
constexpr uint8 MAX_GUILD_LEVEL = 25;

// XP multiplier from Fast Track (stacks two ranks).
inline float FastTrackXpMultiplier(uint8 guildLevel)
{
    float m = 1.0f;
    if (guildLevel >= 2)
        m += 0.05f;
    if (guildLevel >= 4)
        m += 0.05f;
    return m;
}

// Mr Popularity-style reputation bonus.
inline float ReputationMultiplier(uint8 guildLevel)
{
    float m = 1.0f;
    if (guildLevel >= 6)
        m += 0.05f;
    if (guildLevel >= 15)
        m += 0.05f;
    return m;
}

// Honorable Mention.
inline float HonorMultiplier(uint8 guildLevel)
{
    if (guildLevel >= 18)
        return 1.10f;
    return 1.0f;
}

// Reinforce: restores 20% of death durability loss.
inline bool HasReinforce(uint8 guildLevel)
{
    return guildLevel >= 16;
}

inline uint32 ReinforceRestorePoints(uint8 guildLevel, uint32 lostPoints)
{
    if (!HasReinforce(guildLevel))
        return 0;

    return lostPoints / 5;
}

// Cash Flow rank 0 / 1 / 2 from looted enemy money.
inline uint8 CashFlowRank(uint8 guildLevel)
{
    if (guildLevel >= 14)
        return 2;
    if (guildLevel >= 8)
        return 1;
    return 0;
}

inline bool HasWorkingOvertime(uint8 guildLevel)
{
    return guildLevel >= 10;
}

// Mount speed perk (spell applied separately if configured).
inline bool HasMountSpeedPerk(uint8 guildLevel)
{
    return guildLevel >= 5;
}

inline bool HasMobileBanking(uint8 guildLevel)
{
    return guildLevel >= 20;
}

inline bool HasMassResurrection(uint8 guildLevel)
{
    return guildLevel >= 25;
}

} // namespace GuildPerks

#endif
