/*
 * mod-guild-levels — configuration singleton.
 */

#ifndef MOD_GUILD_LEVELS_CONFIG_H_
#define MOD_GUILD_LEVELS_CONFIG_H_

#include "Define.h"

class GuildLevelsConfig
{
public:
    static GuildLevelsConfig* instance();

    void Load(bool reload);

    [[nodiscard]] bool Enable() const { return _enable; }
    [[nodiscard]] bool AddonSync() const { return _addonSync; }
    [[nodiscard]] float XpFromKillPlayerXpPct() const { return _xpKillPct; }
    [[nodiscard]] float XpFromQuestPlayerXpPct() const { return _xpQuestPct; }
    [[nodiscard]] uint32 XpExploreFlat() const { return _xpExplore; }
    [[nodiscard]] uint32 XpKillBonusFlat() const { return _xpKillFlat; }
    [[nodiscard]] uint32 DailyXpCap() const { return _dailyCap; }
    [[nodiscard]] uint32 WeeklyXpCap() const { return _weeklyCap; }
    [[nodiscard]] float CashFlowLootPct1() const { return _cash1; }
    [[nodiscard]] float CashFlowLootPct2() const { return _cash2; }
    [[nodiscard]] uint32 MountSpeedSpellId() const { return _mountSpell; }
    [[nodiscard]] uint32 MobileBankingSpellId() const { return _mobileBankingSpell; }
    [[nodiscard]] uint32 MassResurrectionSpellId() const { return _massResurrectionSpell; }
    [[nodiscard]] uint32 MobileBankingGameObjectEntry() const { return _mobileBankingGameObject; }
    [[nodiscard]] uint32 MobileBankingDurationMs() const { return _mobileBankingDurationMs; }

private:
    GuildLevelsConfig() = default;

    bool _enable = true;
    bool _addonSync = true;
    float _xpKillPct = 0.08f;
    float _xpQuestPct = 0.06f;
    uint32 _xpExplore = 35;
    uint32 _xpKillFlat = 8;
    uint32 _dailyCap = 6200000;
    uint32 _weeklyCap = 0;
    float _cash1 = 0.05f;
    float _cash2 = 0.10f;
    uint32 _mountSpell = 0;
    uint32 _mobileBankingSpell = 0;
    uint32 _massResurrectionSpell = 0;
    uint32 _mobileBankingGameObject = 0;
    uint32 _mobileBankingDurationMs = 60000;
};

#define sGuildLevelsConfig GuildLevelsConfig::instance()

#endif
