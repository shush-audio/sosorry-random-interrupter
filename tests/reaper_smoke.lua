-- SoSorry real-host smoke: insert VST3 + CLAP, render 4 s of each via Reaper
-- Run with an isolated HOME containing .vst3/SoSorry.vst3 and .clap/SoSorry.clap,
-- an ALSA null default device (~/.asoundrc: pcm.!default { type null }), and
-- reaper.ini [reaper] linux_audio_mode=1. Usage: REAPER reaper_smoke.lua
local T = os.getenv("HOME")
local M = T .. "/Documents/REAPER Media"
local log = io.open(T .. "/reaper_script.log", "w")
local function L(s) log:write(s .. "\n"); log:flush() end

-- 41824 = File: Render project, using the most recent render settings (no dialog)
local renderCmd = 41824
L("using render command " .. renderCmd)

reaper.InsertTrackAtIndex(0, true)
reaper.InsertTrackAtIndex(1, true)
local tr0 = reaper.GetTrack(0, 0)
local tr1 = reaper.GetTrack(0, 1)
local fx0 = reaper.TrackFX_AddByName(tr0, "VST3: SoSorry", false, -1)
if fx0 < 0 then fx0 = reaper.TrackFX_AddByName(tr0, "SoSorry", false, -1) end
local fx1 = reaper.TrackFX_AddByName(tr1, "CLAP: SoSorry", false, -1)
if fx1 < 0 then fx1 = reaper.TrackFX_AddByName(tr1, "SoSorry", false, -1) end
L("VST3 fx index = " .. fx0 .. ", CLAP fx index = " .. fx1)
if fx0 < 0 or fx1 < 0 then L("FAIL insert"); reaper.Main_OnCommand(40004, 0) return end

reaper.SetMediaTrackInfo_Value(tr1, "I_MUTE", 1) -- render VST3 first
reaper.GetSetProjectInfo(0, "RENDER_SETTINGS", 0, true)      -- master mix
reaper.GetSetProjectInfo(0, "RENDER_BOUNDSFLAG", 0, true)   -- custom time bounds
reaper.GetSetProjectInfo(0, "RENDER_STARTPOS", 0, true)
reaper.GetSetProjectInfo(0, "RENDER_ENDPOS", 4, true)
reaper.GetSetProjectInfo(0, "RENDER_SRATE", 48000, true)
reaper.GetSetProjectInfo(0, "RENDER_CHANNELS", 2, true)
reaper.GetSetProjectInfo(0, "RENDER_TAILFLAG", 0, true)
reaper.GetSetProjectInfo_String(0, "RENDER_PATTERN", "reaper_vst3.wav", true)

local phase = 0
local function stable(path)
  local f = io.open(path, "rb")
  if not f then return false end
  local s = f:seek("end"); f:close()
  return s and s > 1000
end
local function tick()
  if phase == 0 then
    reaper.Main_OnCommand(renderCmd, 0)
    L("render vst3 triggered")
    phase = 1
  elseif phase == 1 then
    if stable(M .. "/reaper_vst3.wav") then
      L("vst3 wav present")
      reaper.SetMediaTrackInfo_Value(tr0, "I_MUTE", 1)
      reaper.SetMediaTrackInfo_Value(tr1, "I_MUTE", 0)
      reaper.GetSetProjectInfo_String(0, "RENDER_PATTERN", "reaper_clap.wav", true)
      reaper.Main_OnCommand(renderCmd, 0)
      L("render clap triggered")
      phase = 2
    end
  elseif phase == 2 then
    if stable(M .. "/reaper_clap.wav") then
      L("clap wav present; DONE")
      local d = io.open(T .. "/reaper_done", "w"); d:write("ok"); d:close()
      phase = 3
    end
  end
  if phase < 3 then reaper.defer(tick) end
end
reaper.defer(tick)