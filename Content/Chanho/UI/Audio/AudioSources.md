# Catch It! sound sources

Sound effects below are CC0 1.0. The menu BGM uses CC BY 4.0 and requires attribution (see Menu music).
License: https://creativecommons.org/publicdomain/zero/1.0/

| Project asset | Creator / original | Source |
|---|---|---|
| S_UI_Click | Kenney / Interface Sounds, Audio/click_001.ogg | https://kenney.nl/assets/interface-sounds |
| S_ItemAcquire | Kenney / Interface Sounds, Audio/confirmation_001.ogg | https://kenney.nl/assets/interface-sounds |
| S_KeyAcquire | eqylizer / High-Pitched Two-Note Notification (624598) | https://freesound.org/people/eqylizer/sounds/624598/ |
| S_SearchDrawer | Nox_Sound / Object_Drawer_Wood_Open.wav (486081) | https://freesound.org/people/Nox_Sound/sounds/486081/ |

Freesound recordings use the publicly available HQ MP3 previews, not the login-only original downloads. Public preview URLs:
- https://cdn.freesound.org/previews/624/624598_13772754-hq.mp3
- https://cdn.freesound.org/previews/486/486081_9250976-hq.mp3

Converted to mono, 48 kHz, 16-bit PCM WAV; leading silence trimmed. No pitch changes. Source WAVs are kept under SourceArt/Chanho/Audio/ at the project root for reimport (outside Content to prevent automatic duplicate imports). SoundWave volume is reduced for in-game balance.

Optional credits: UI sounds by Kenney; key notification by eqylizer; wooden drawer by Nox_Sound (CC0).

## Footsteps

S_Footstep_01/02/03 are original project-generated soft cartoon steps, not recordings of shoes. Each is a 0.14 s descending sine tone with a quiet filtered-noise puff and a smooth attack/decay. Three pitch variants reduce repetition. The generated WAV source files are retained in SourceArt/Chanho/Audio/; SoundWave volume is 0.40 and pitch is 1.0, with slight runtime pitch variation.

These generated step sounds are dedicated to CC0 1.0 for reuse with the project. They replace the earlier Kenney carpet recordings.

## Mix revision

S_SearchDrawer keeps the Nox_Sound recording above. Its source amplitude is boosted by 4 (+12 dB) without clipping, with 5 ms edge fades to prevent start/end clicks. SoundWave volume is now 1.0 (previously 0.70). Footstep volume is reduced so drawer searches remain audible while walking. Sound playback logic and distance attenuation are unchanged.

## Push doors

S_DoorOpen: Kenney RPG Audio 1.0, Audio/doorOpen_1.ogg.
S_DoorClose: Kenney RPG Audio 1.0, Audio/doorClose_2.ogg.
Source: https://kenney.nl/assets/rpg-audio
License: CC0 1.0; original package license retained as SourceArt/Chanho/Audio/KenneyRPG_License.txt.

Converted to mono 48 kHz 16-bit PCM WAV, silence trimmed, gently peak-compressed and adjusted to approximately 0.11 RMS to match the drawer search level, with 5 ms edge fades. Reimport WAVs are retained in SourceArt/Chanho/Audio/. SoundWave volume is 1.0 and pitch is 1.05. Uses the same spatial attenuation as drawer searches (full level within 1 m, fades out at 10 m).

## Menu music

S_MenuBGM: "Sneaky Adventure" by Kevin MacLeod (incompetech.com).
Source: https://incompetech.com/music/royalty-free/index.html?isrc=USUAN1100644
Original download: https://incompetech.com/music/royalty-free/mp3-royaltyfree/Sneaky%20Adventure.mp3
License: Creative Commons Attribution 4.0 (CC BY 4.0), https://creativecommons.org/licenses/by/4.0/
This music is NOT CC0. Attribution is shown in the in-game Credits screen.

The original MP3 is retained as SourceArt/Chanho/Audio/S_MenuBGM.mp3. Imported directly without edits; SoundWave volume 0.25 and looping enabled. A 0.7 s fade-in is applied at runtime. Music stops when the main-menu widget is removed or the world changes.

## Match phase cues

S_Blackout: Kenney Interface Sounds 1.0, Audio/switch_001.ogg, layered with a quieter, low-pass-filtered Kenney Digital Audio 1.0 Audio/lowDown.ogg (0.11 s offset).
S_ChaseStart: a 0.14 s band-pass-filtered segment of Kenney Sci-fi Sounds 1.0 Audio/computerNoise_000.ogg, followed by Kenney Digital Audio 1.0 Audio/twoTone1.ogg (0.16 s offset).

Sources: https://kenney.nl/assets/interface-sounds ; https://kenney.nl/assets/digital-audio ; https://kenney.nl/assets/sci-fi-sounds
License: CC0 1.0. Package licenses are retained in SourceArt/Chanho/Audio/KenneyInterface_License.txt, KenneyDigital_License.txt, and KenneySciFi_License.txt.

Edited into short mono 48 kHz 16-bit PCM WAV cues, silence trimmed and short edge fades applied. Peaks are limited to 0.72 and source RMS to at most 0.15; SoundWave volume 0.85, no looping. Reimport WAVs are retained in SourceArt/Chanho/Audio/. The HUD observes replicated PreChase (blackout) and Chasing (radio-style alert) transitions, playing one local 2D cue per change. Initial state synchronization stays silent; no timing, lighting, or GameMode logic is changed.

## Hiding

S_Hide: Kenney RPG Audio 1.0, Audio/cloth1.ogg.
Source: https://kenney.nl/assets/rpg-audio
License: CC0 1.0; package license already retained as SourceArt/Chanho/Audio/KenneyRPG_License.txt.
Original OGG retained as SourceArt/Chanho/Audio/S_Hide.ogg for reimport. Imported directly, volume 0.65, no looping.

Plays once after the server accepts entry into a hiding furniture actor. Exiting, police checks, rejected interactions, and initial replicated state do not trigger it. Spatialized at the furniture location, full level within 1 m and fades out at 5 m. Existing hiding and arrest logic is unchanged.

## Item use sounds (2026-11-18)

- S_UseEnergyDrink: OwlStorm, Gulp (2), CC0. https://freesound.org/people/OwlStorm/sounds/151233/ ; HQ preview https://cdn.freesound.org/previews/151/151233_140737-hq.mp3 . Silence trimmed and two gulps joined with a short pause.
- S_UseTrap: Kenney RPG Audio, clothBelt.ogg and metalLatch.ogg (CC0), handling plus latch layered at 0.18 s. https://kenney.nl/assets/rpg-audio . Download mirror: https://opengameart.org/sites/default/files/RPGsounds_Kenney.zip . Existing KenneyRPG_License.txt applies.
- S_UseDetector: original project-generated two short 1050 Hz beeps with a quiet 2100 Hz harmonic.
- S_UseTaser: original project-generated short gated electric buzz with filtered noise, 115 Hz body and 1800 Hz edge.

Original synthesized sounds may be reused under CC0. Mono 48 kHz / 16-bit WAV sources and the source recordings are retained under SourceArt/Chanho/Audio/. No looping. Sounds play once locally when the owned inventory changes from an item to None; acquisition, replacement and initial binding do not trigger use sounds. If inventory later gains a discard path, replace this consumption observation with a dedicated use event.


## Combat sounds (2026-11-20)
- S_BatonSwing: original generated air whoosh, 0.24s.
- S_HitCute: A_kn, Cartoon-style male pain and hit vocal sfx (CC0). https://freesound.org/people/A_kn/sounds/711858/ . Second short vocal trimmed, pitch/speed raised 1.45x, faded and normalized. Source retained in SourceArt/Chanho/Audio/Combat_Hurt_Source.mp3.


## Active hurt voice replacement (2026-11-20)
S_HitCute now uses Hurt3 - "Heeh!" by Lemonjolly, https://freesound.org/people/lemonjolly/sounds/273920/ . Licensed under CC BY 4.0: https://creativecommons.org/licenses/by/4.0/ . Changes: mono mix, silence trim, 1.12x pitch/speed, fades and volume normalization. Attribution also shown in main menu credits. Earlier A_kn vocal is no longer used by S_HitCute.
