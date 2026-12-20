--[[
  Guild Levels — server sync (no AIO required).
  Server sends whisper LANG_ADDON: "GuildLevels\tSTATE\t..." or "GuildLevels\tCLEAR".
  Request refresh: SendAddonMessage("GuildLevels", "PULL", "GUILD") (blocked from guild chat by server).
]]

local ADDON_NAME = "GuildLevels"
local MSG_PREFIX = "GuildLevels"

local eventFrame = CreateFrame("Frame")
eventFrame:RegisterEvent("ADDON_LOADED")
eventFrame:RegisterEvent("PLAYER_LOGIN")
eventFrame:RegisterEvent("PLAYER_GUILD_UPDATE")
eventFrame:RegisterEvent("CHAT_MSG_WHISPER")
eventFrame:RegisterEvent("CHAT_MSG_ADDON")

local function RequestServerSync()
    if GetGuildInfo("player") then
        SendAddonMessage(MSG_PREFIX, "PULL", "GUILD")
    elseif not IsInGuild() then
        GuildLevelsUI.ApplyPayload(nil)
    end
end

local function IsSelf(sender)
    local name = UnitName("player")
    if not name or not sender then
        return false
    end
    if sender == name then
        return true
    end
    local character, realm = sender:match("^([^-]+)%-(.+)$")
    return character == name and realm:gsub("%s", "") == GetRealmName():gsub("%s", "")
end

local function ParseStateLine(msg)
    -- GuildLevels\tSTATE\tlevel\txp\tprev\tnext\ttoday\tweek\tgid\tname
    local a, b, c, d, e, f, g, h, i, j = strsplit("\t", msg, 10) -- delim, string [, max]
    if a ~= MSG_PREFIX or b ~= "STATE" then
        return nil
    end
    local level = tonumber(c) or 1
    local xp = tonumber(d) or 0
    local prev = tonumber(e) or 0
    local nxt = tonumber(f) or 0
    local today = tonumber(g) or 0
    local week = tonumber(h) or 0
    local gid = tonumber(i) or 0
    local gname = j or ""
    return {
        level = level,
        xp = xp,
        prev = prev,
        nextXp = nxt,
        today = today,
        week = week,
        guildId = gid,
        guildName = gname,
    }
end

local function OnAddonPayload(msg)
    if not msg or msg == "" then
        return
    end
    if strsub(msg, 1, #MSG_PREFIX) ~= MSG_PREFIX then
        return
    end
    if msg == MSG_PREFIX .. "\tCLEAR" then
        GuildLevelsUI.ApplyPayload(nil)
        return
    end
    local data = ParseStateLine(msg)
    if data then
        GuildLevelsUI.ApplyPayload(data)
    end
end

eventFrame:SetScript("OnEvent", function(self, event, ...)
    if event == "ADDON_LOADED" then
        local name = ...
        -- Wrath clients receive CHAT_MSG_ADDON without a prefix registration API.
        if name == ADDON_NAME and type(RegisterAddonMessagePrefix) == "function" then
            RegisterAddonMessagePrefix(MSG_PREFIX)
        end
    elseif event == "PLAYER_LOGIN" or event == "PLAYER_GUILD_UPDATE" then
        RequestServerSync()
    elseif event == "CHAT_MSG_WHISPER" then
        local msg, sender = ...
        if IsSelf(sender) then
            OnAddonPayload(msg)
        end
    elseif event == "CHAT_MSG_ADDON" then
        local prefix, body, channel, sender = ...
        if prefix == MSG_PREFIX and channel == "WHISPER" and IsSelf(sender) then
            OnAddonPayload(MSG_PREFIX .. "\t" .. tostring(body or ""))
        end
    end
end)

SLASH_GUILDLEVELS1 = "/guildlevelsui"
SLASH_GUILDLEVELS2 = "/glui"
SlashCmdList["GUILDLEVELS"] = function()
    if GuildLevelsUI and GuildLevelsUI.Toggle then
        GuildLevelsUI.Toggle()
    end
end

SLASH_GUILDLEVELSPULL1 = "/glpull"
SlashCmdList["GUILDLEVELSPULL"] = function()
    RequestServerSync()
end
