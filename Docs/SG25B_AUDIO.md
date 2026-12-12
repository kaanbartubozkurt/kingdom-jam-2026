# SG-25B physical comedy audio

The nine project-supplied masters came from `Desktop/SCAPEGOAT_Audio/Polish/Mastered/`. The adjacent `Raw` folder contains the MP3 outputs. The supplied log records ElevenLabs Sound Effects model `eleven_text_to_sound_v2` on 12 December 2026, with a loop requested for the festival bed. The account plan, mastering chain and license terms are absent from the source record. [Generation log](SG25B_AUDIO_GENERATION.csv) · [Master SHA-256 hashes](SG25B_AUDIO_SHA256.txt)

The imported takes are 48 kHz, 16-bit PCM masters. The eight mono effects measure 0.80–1.76 seconds. The stereo ambience is 12 seconds and loops in Unreal. Across the nine files, measured integrated loudness ranges from −24.0 to −21.0 LUFS, and the highest true peak is −2.0 dBTP. The import lives under `/Game/Scapegoat/Audio/Polish/`.

## Cue choices

The baseline had 27 mono, non-looping SoundWaves, of which 26 were registered in the audio component. The extra asset is `VO_King_Challenge`. The updated bank has 35 registered cues. The legacy masters provided level references for the gameplay mix. The generic horn hit measures −27.4 LUFS, barrel crash −22.4 LUFS and king impact −23.3 LUFS. The king's dialogue ranges from −24.4 to −18.3 LUFS.

| Cue | Uses the existing event | Mix decision |
|---|---|---|
| Armor impact | Confirmed goat horn contact with a guard | Replaces the generic headbutt on that contact. Heavy hits sound stronger and lower than light hits. |
| Armor fall | Guard knockdown reaches the floor, including the grounded animation fallback | Plays at the fall dust source. The king keeps his existing fall cue. |
| Spear clatter | The loose spear makes its first upward-facing static contact with a solver impulse | One cue per release. The waveform supplies the settling rattles. |
| King grunt | Eligible body impact on the king | Takes the existing king-impact accent slot on a direct hit when the vocal is available. The horn contact and scripted VO keep their cues. |
| Guard surprise | A heavy impact or interruption | A shared cooldown with the grunt and dialogue priority limit reaction overlap. |
| Water splash and fire extinguish | The barrel successfully douses the brazier | Replace the generic crash with a splash at the barrel and a quieter hiss at the fire. The reserve barrel can trigger a new pair after the fire relights. |
| Wood collapse | A meaningful wooden prop relay or fast character contact | Uses the existing physical impact evidence and known wooden props. The generic crash remains for other materials and lighter cases. |
| Festival ambience | Start of a full festival round | One quiet stereo loop per round. It ducks under speech, follows game pause, and stops on restart or menu travel. Crowd cheers and gasps remain discrete cues. |

Spatial one-shots use a 4 m near field and 11.5 m falloff. Physical reaction voices yield to king dialogue. The festival bell, fanfare, catapult, bond, goat and ending cues retain their existing events.

## Local review

The Win64 Development candidate is archived under `Saved/SG25B/Package/Windows`. Open `KingdomJam.exe` from that folder and choose **Play**. The cook uses the greybox courtyard.

The existing `Scapegoat.GuardCharacter`, `Scapegoat.DynamicFestival` and `Scapegoat.Sabotage` fixtures exercise the physical events. Run `Scapegoat.FullGame` with `-ScapegoatFestivalAudioSmoke -SG25BAudio` to check the full festival, the same looping bed across day changes and pause, a fresh bed after restart, and cleanup when returning to the main menu. With `LogKingdomJam` at Verbose, `SG25B` log lines report each submitted cue and its mix settings.

The rendered 60 FPS fixtures submitted all nine cues to the audio device. The shipped executable completed a rendered victory and passed the two-round audio test with rendering disabled. The two-round test covered all five days, both catapult outcomes and the trip back to the main menu. The archive manifest contains one map and all 36 SoundWaves.
