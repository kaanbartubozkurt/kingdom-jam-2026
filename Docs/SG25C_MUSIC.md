# SG-25C soundtrack

The three supplied masters came from `Desktop/SCAPEGOAT_Audio/Music/Final/`. They are stereo 48 kHz, 16-bit PCM. The accompanying generation log records ElevenLabs Music model `music_v2_5` on 12 December 2026. Royal Festival and Royal Ceremony match the A and B previews byte for byte. The final Chaos master comes from the extended composition, whose supplied plan uses a 28-second uploaded reference segment followed by 62- and 70-second sections. The A/B/C generation log describes the original previews. The final plan and raw MP3 are separate from that log. The supplied records leave account and licensing terms unspecified.

[Preview generation log](SG25C_MUSIC_GENERATION.csv) · [Final Chaos composition plan](SG25C_CHAOS_COMPOSITION.json)

| Supplied master | Duration | Integrated loudness | True peak | SHA-256 |
|---|---:|---:|---:|---|
| `MUS_Royal_Festival.wav` | 30.041 s | −20.0 LUFS | −7.4 dBTP | `8a363d9232c03b5f55664340839b317cf81bad785bb56a945247df549bc2c2c4` |
| `MUS_Royal_Ceremony.wav` | 30.041 s | −19.9 LUFS | −6.7 dBTP | `2b159f8652d13778c2d4574f4de514866b80d72c87dfbe25736c0b8a874a626f` |
| `MUS_Courtyard_Chaos.wav` | 160.026 s | −19.7 LUFS | −6.4 dBTP | `17af91e105768a3a5507caddaf52f7c43e3afafeaa36d14977bffec51d8a1aee` |

The raw final Chaos MP3, `C_Courtyard_Chaos_Final.mp3`, has SHA-256 `c4110ef5bcaaf0073795ac414856ec774b282a09e721a17fdc3e32e2ceee0654`.

The menu import is a 28.965-second loop at −20.0 LUFS and −8.3 dBTP. A one-second equal-power overlap blends the source from 28.985 s with the source from 0.020 s. The resulting loop starts at 1.020 s, and the sample before its wrap is the preceding frame from the same source position on both channels. The loop is stored as PCM in Unreal. Its prepared WAV SHA-256 is `1ccb53a8d0132b99c2e07723b42e27e03f60addd5828c5f09a609170ff3d02e2`. Ceremony and Chaos use their supplied masters.

The main menu plays the Royal Festival loop. Day 1 starts Royal Ceremony. The 20-second day boundary brings in Courtyard Chaos over a 0.9-second crossfade. Days 3–5 keep the same player and playback position. Important king dialogue lowers the music by approximately 2.9 dB, with a gentler return afterward. Victory uses a 1.2-second fade and defeat uses a 0.65-second fade. Restart and menu travel stop the old round's players.

The editor build and the audio-enabled `Scapegoat.FullGame` fixture passed. The fixture ran three festival rounds with `-ScapegoatFestivalAudioSmoke -SG25BAudio -SG25CMusic`. It checked the crossfade, music continuity across day changes, dialogue ducking, pause and resume, fresh playback on restart, victory and defeat fades, and the menu loop on return.
