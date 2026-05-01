/*
 * mod-guild-levels — configuration loader.
 */

#include "GuildLevelsConfig.h"
#include "Config.h"
#include "Log.h"

GuildLevelsConfig* GuildLevelsConfig::instance()
{
    static GuildLevelsConfig inst;
    return &inst;
}

void GuildLevelsConfig::Load(bool reload)
{
    if (reload)
        LOG_INFO("module", "GuildLevels: reloading configuration.");

    _enable = sConfigMgr->GetOption<bool>("GuildLevels.Enable", true);
    _addonSync = sConfigMgr->GetOption<bool>("GuildLevels.AddonSync", true);
    _xpKillPct = sConfigMgr->GetOption<float>("GuildLevels.XpFromKillPlayerXpPct", 0.08f);
    _xpQuestPct = sConfigMgr->GetOption<float>("GuildLevels.XpFromQuestPlayerXpPct", 0.06f);
    _xpExplore = sConfigMgr->GetOption<uint32>("GuildLevels.XpExploreFlat", 35);
    _xpKillFlat = sConfigMgr->GetOption<uint32>("GuildLevels.XpKillBonusFlat", 8);
    _dailyCap = sConfigMgr->GetOption<uint32>("GuildLevels.DailyXpCap", 6200000);
    _weeklyCap = sConfigMgr->GetOption<uint32>("GuildLevels.WeeklyXpCap", 0);
    _cash1 = sConfigMgr->GetOption<float>("GuildLevels.CashFlowLootPct1", 0.05f);
    _cash2 = sConfigMgr->GetOption<float>("GuildLevels.CashFlowLootPct2", 0.10f);
    _mountSpell = sConfigMgr->GetOption<uint32>("GuildLevels.MountSpeedSpellId", 80000011);

    if (_xpKillPct < 0.f)
        _xpKillPct = 0.f;
    if (_xpQuestPct < 0.f)
        _xpQuestPct = 0.f;
    if (_cash1 < 0.f)
        _cash1 = 0.f;
    else if (_cash1 > 1.f)
        _cash1 = 1.f;

    if (_cash2 < 0.f)
        _cash2 = 0.f;
    else if (_cash2 > 1.f)
        _cash2 = 1.f;
}
