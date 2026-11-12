# Catch It! sound sources

All sounds are CC0 1.0; commercial use and editing are permitted.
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
