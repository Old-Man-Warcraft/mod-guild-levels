/*
 * mod-guild-levels — GM / debug commands.
 */

#include "GuildLevelMgr.h"
#include "GuildLevelsConfig.h"

#include "Chat.h"
#include "ChatCommand.h"
#include "Player.h"
#include "ScriptMgr.h"

using namespace Acore::ChatCommands;

namespace
{
uint32 ResolveGuildId(ChatHandler* handler)
{
    if (Player* sel = handler->getSelectedPlayer())
        if (sel->GetGuildId())
            return sel->GetGuildId();

    if (Player* self = handler->GetPlayer())
        if (self->GetGuildId())
            return self->GetGuildId();

    return 0;
}
} // namespace

class guild_levels_commandscript : public CommandScript
{
public:
    guild_levels_commandscript() : CommandScript("guild_levels_commandscript") { }

    ChatCommandTable GetCommands() const override
    {
        static ChatCommandTable guildLevelsTable =
        {
            { "reload",   HandleReload,   SEC_ADMINISTRATOR, Console::Yes },
            { "info",     HandleInfo,     SEC_GAMEMASTER,    Console::Yes },
            { "setlevel", HandleSetLevel, SEC_ADMINISTRATOR, Console::Yes },
            { "setxp",    HandleSetXp,    SEC_ADMINISTRATOR, Console::Yes },
            { "addxp",    HandleAddXp,    SEC_ADMINISTRATOR, Console::Yes },
            { "",         HandleInfo,     SEC_GAMEMASTER,    Console::Yes },
        };

        static ChatCommandTable root = { { "guildlevels", guildLevelsTable } };
        return root;
    }

    static bool HandleReload(ChatHandler* handler)
    {
        sGuildLevelsConfig->Load(true);
        handler->SendSysMessage("GuildLevels: configuration reloaded.");
        return true;
    }

    static bool HandleInfo(ChatHandler* handler)
    {
        uint32 const gid = ResolveGuildId(handler);
        if (!gid)
        {
            handler->SendSysMessage("GuildLevels: no guild (select a player in a guild or join one).");
            return false;
        }

        sGuildLevelMgr->EnsureProgressRow(gid);

        GuildProgressState st{};
        if (!sGuildLevelMgr->LoadProgress(gid, st))
        {
            handler->SendSysMessage("GuildLevels: no progression row for this guild.");
            return false;
        }

        uint64 const next = (st.level >= GuildLevelMgr::MaxGuildLevel())
            ? st.xp
            : GuildLevelMgr::CumulativeXpForLevel(st.level + 1);

        handler->SendSysMessage(Acore::StringFormat(
            "GuildLevels: guild {} — level {} — xp {} — next threshold {}",
            gid, uint32(st.level), st.xp, next));
        return true;
    }

    static bool HandleSetLevel(ChatHandler* handler, uint8 newLevel)
    {
        uint32 const gid = ResolveGuildId(handler);
        if (!gid)
        {
            handler->SendSysMessage("GuildLevels: no guild context.");
            return false;
        }

        sGuildLevelMgr->EnsureProgressRow(gid);
        sGuildLevelMgr->SetGuildLevel(gid, newLevel);
        handler->SendSysMessage(Acore::StringFormat("GuildLevels: guild {} set to level {}.", gid, uint32(newLevel)));
        return true;
    }

    static bool HandleSetXp(ChatHandler* handler, uint64 xp)
    {
        uint32 const gid = ResolveGuildId(handler);
        if (!gid)
        {
            handler->SendSysMessage("GuildLevels: no guild context.");
            return false;
        }

        sGuildLevelMgr->EnsureProgressRow(gid);
        sGuildLevelMgr->SetGuildXp(gid, xp);
        handler->SendSysMessage(Acore::StringFormat("GuildLevels: guild {} xp set to {}.", gid, xp));
        return true;
    }

    static bool HandleAddXp(ChatHandler* handler, uint32 amount)
    {
        uint32 const gid = ResolveGuildId(handler);
        if (!gid)
        {
            handler->SendSysMessage("GuildLevels: no guild context.");
            return false;
        }

        sGuildLevelMgr->EnsureProgressRow(gid);
        Player* inv = handler->GetPlayer();
        sGuildLevelMgr->AddGuildXP(gid, amount, inv);
        handler->SendSysMessage(Acore::StringFormat("GuildLevels: added {} guild XP to {}.", amount, gid));
        return true;
    }
};

void AddSC_guild_levels_commands()
{
    new guild_levels_commandscript();
}
