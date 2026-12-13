# AI usage

Submission disclosure for Scapegoat by Supper’s Ready. The inventory covers the production baseline at `5ab5f5eae0ebde6e57bfee14dc3f7b11eff72f4e`. Update it after the final DevB level delivery and confirm the organizer’s fields.

## Player-facing disclosure

The team used ChatGPT to develop the game design and help write design documents. OpenAI Codex substantially assisted implementation, including Unreal C++ gameplay, tuning, tests and build diagnostics. The team used generative AI for some 3D meshes and textures, voice performances, sound effects and music, then adapted and integrated the results in Unreal Engine. The packaged game uses local assets and has no runtime generative AI service.

## Evidence and outstanding confirmation

| Area | Evidence of actual use | Confirm before submission |
| --- | --- | --- |
| 3D art and textures | Embedded Meshy markers in 75 baseline asset packages, including meshes and related textures or materials for the goat, King, guard and spear, spectators, several courtyard structures and props, and landing assets. DevB’s deliveries and character source files document integration and rigging. | DevB to reconcile the final asset ledger and generation-time plan, and confirm any uploaded reference rights. Individual tool attribution remains open for families that lack supporting records, including the catapult and royal decorations. |
| Voice and effects | ElevenLabs generation and selection logs document King V2 dialogue, the signature goat voice, and selected physical, guard, ability and catcher effects. The final roster also includes team-recorded takes. | Record the plan and terms at generation, confirm the applicable voice rights, and retain any required provider credits. |
| Music | The ElevenLabs `music_v2_5` ledger records Royal Festival, His Majesty’s Great Folly (used as Royal Ceremony), and the original Courtyard Chaos preview. The final Royal Chaos cue continues that preview through the reference upload documented below. | Confirm the account plan, applicable music terms and credits for both the previews and the continuation. |
| Menu visuals | The menu sources describe Blender renders of existing character rigs and a scene backdrop. Some source character assets have Meshy provenance. | Include derivative menu imagery when applicable to the final credits and disclosure. |
| Development and design | ChatGPT assisted design and design documentation. OpenAI Codex substantially assisted gameplay implementation, tuning, tests, build diagnostics and submission documentation. | Confirm whether the team used additional tools and whether the organizer requires a separate development declaration. |

[Character and menu source notes](../../CharacterSource/Menu/README.md) · [SFX generation ledger](../SG25B_AUDIO_GENERATION.csv) · [King generation ledger](../SG28C_KING_V2_GENERATION.csv) · [King short takes](../SG28F_KING_V2_SHORT_TAKES.csv) · [Final audio source ledger](../SG46_AUDIO_SOURCES.json)

## Royal Chaos reference chain

1. The local and checked-in generation ledgers have matching rows. The C row records the original `C_Courtyard_Chaos` preview, generated on 12 December 2026 using `music_v2_5` with a 30,000 ms request. The local raw MP3 decodes to about 30.041 seconds and its audio matches the saved preview WAV.
2. The recorded project generation procedure names `Music/Raw/C_Courtyard_Chaos.mp3` as the multipart file for the ElevenLabs `/v1/music/upload` endpoint. It saves the returned song ID to `Music/C_ReferenceSongId.txt`. The saved upload ID differs from the original generation ID and matches both the 0–28 second chunk and the 0–28 second conditioning reference in the local and tracked continuation plans. The plan follows with 62- and 70-second sections. The local procedure, saved ID and matching plan establish the project-side upload chain. A separate provider receipt is absent from the source bundle.
3. The final 160.026-second MP3 and WAV match the SHA-256 values recorded at soundtrack integration. Their decoded audio agrees, and the Unreal SoundWave’s import metadata identifies the final WAV. The documented 28 seconds describe the reference range in the request.

| Audio evidence | SHA-256 |
| --- | --- |
| `Music/Raw/C_Courtyard_Chaos.mp3` | `c2a41cea4c1a8abf38519deeab84e553f7fba6330687b3a59d346ad677a837ac` |
| `Music/Raw/C_Courtyard_Chaos_Final.mp3` | `c4110ef5bcaaf0073795ac414856ec774b282a09e721a17fdc3e32e2ceee0654` |
| `Music/Final/MUS_Courtyard_Chaos.wav` | `17af91e105768a3a5507caddaf52f7c43e3afafeaa36d14977bffec51d8a1aee` |

[Preview ledger](../SG25C_MUSIC_GENERATION.csv) · [Continuation plan](../SG25C_CHAOS_COMPOSITION.json) · [Soundtrack integration record](../SG25C_MUSIC.md) · [ElevenLabs upload API](https://elevenlabs.io/docs/api-reference/music/upload)

Keep provider account records, raw prompts and reference files in the private evidence bundle. If submitting on itch.io, mark the applicable generative AI content in the dashboard and use the organizer’s confirmed fields for development assistance. [itch.io AI disclosure guidance](https://itch.io/docs/creators/quality-guidelines#ai-disclosure) · [License inventory](THIRD_PARTY_ASSETS.md)
