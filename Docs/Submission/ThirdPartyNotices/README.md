# Windows distribution notices

Scapegoat uses Unreal® Engine. Unreal® is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere.

Unreal® Engine, Copyright 1998 – 2026, Epic Games, Inc. All rights reserved.

The inventory below uses the actual SG50A Win64 Shipping fallback at source commit `fd69a8506a40b70f4120398ffa7fe9bfafb9b791` and Unreal Engine 5.7.4. Carry this notice directory with the final package after checking its staged files and versions. All 13 staged third-party DLLs and both Visual C++ installers matched an installed engine file byte for byte.

| Staged runtime dependency | Version evidence | Notice or source |
| --- | --- | --- |
| `D3D12Core.dll`, `d3d12SDKLayers.dll` | DirectX 12 Agility SDK 1.616.1. DLL file versions and Epic SDK registration agree. | [Installed Microsoft terms](AgilitySDK-1.616.1.license) |
| `DirectML.dll` | 1.15.2, reported by the staged DLL and listed in Epic’s NNERuntimeORT registrations. | [Installed Microsoft terms](DirectML-1.15.2.license) |
| `tbb12.dll`, `tbbmalloc.dll` | oneTBB 2021.13.0, reported by both DLLs and the installed license. | [Installed license](oneTBB-2021.13.0-LICENSE.txt) · [Version-matched upstream notices](oneTBB-2021.13.0-third-party-programs.txt) |
| `libogg_64.dll`, `libvorbis_64.dll`, `libvorbisfile_64.dll` | The Win64 module rules identify libogg 1.2.2 and libvorbis 1.3.2. The staged Vorbis DLL identifies itself as 1.3.2. Epic’s registrations use a shared Ogg/Vorbis license and list the quality improvements used with libvorbis. | [Installed Ogg/Vorbis notice](Ogg-Vorbis-LICENSE.txt) · [Installed quality improvements notice](Vorbis-Quality-Improvements-LICENSE.txt) |
| `msquic.dll` | 2.2.0.359654 on disk, corresponding to the engine’s `v220` runtime. | [Installed MIT notice](MsQuic-LICENSE.txt) · [Version-matched upstream notices](MsQuic-2.2.0-ThirdPartyNotices.txt) |
| `GFSDK_Aftermath_Lib.x64.dll` | NVIDIA Aftermath 2.23.2.0. Epic’s Aftermath registration identifies the accompanying SDK agreement. | [Installed NVIDIA terms](NVIDIA-Aftermath-SDK-License.txt) |
| `onnxruntime.dll` | File version `1.20.20241119.10.5c1b7cc`. Microsoft identifies the matching build commit in the 1.20.1 release. | [Installed MIT notice](ONNX-Runtime-1.20-LICENSE.txt) · [Version-matched upstream notices](ONNX-Runtime-1.20.1-ThirdPartyNotices.txt) · [Official build metadata](https://www.nuget.org/packages/Microsoft.ML.OnnxRuntime.Managed/1.20.1) |
| `xaudio2_9redist.dll` | Microsoft XAudio 2.9 Redistributable. The DLL reports file version 1.0.0.1. Unreal’s Win64 module rules stage this filename and the staged file matches the installed engine copy. The exact NuGet package and its accompanying terms could not be tied to the DLL by checksum. Confirm them against Epic’s source record if this DLL remains in the final stage. | [Microsoft redistributable guidance](https://learn.microsoft.com/en-us/windows/win32/xaudio2/xaudio2-redistributable) |
| `dbghelp.dll` | File version 10.0.25291.1000. This comes from Unreal’s third-party binaries. Epic’s registration references the Windows SDK redistribution terms and gives no bundled notice file. | [Microsoft SDK terms referenced by Epic](https://learn.microsoft.com/en-us/legal/windows-sdk/license-terms-ewdk) · [Microsoft DbgHelp redistribution guidance](https://learn.microsoft.com/en-us/windows/win32/debug/dbghelp-versions) |
| `vc_redist.x64.exe`, `vc_redist.arm64.exe` | Microsoft Visual C++ prerequisites in the Unreal stage, 14.44.35211.0. The game target is Win64 x64. | [Microsoft Visual C++ redistribution terms and REDIST references](https://learn.microsoft.com/en-us/cpp/windows/redistributing-visual-cpp-files?view=msvc-170) |
| DM Serif Display Regular | The bundled OFL text matches the checked-in font notice and the rehearsal copy byte for byte. | [SIL Open Font License 1.1 and copyright](DMSerifDisplay-OFL.txt) |

Installed notices come from `Engine/Source/ThirdParty/Licenses`. The supplemental notices come from the matching upstream [ONNX Runtime](https://github.com/microsoft/onnxruntime/blob/v1.20.1/ThirdPartyNotices.txt), [oneTBB](https://github.com/uxlfoundation/oneTBB/blob/v2021.13.0/third-party-programs.txt), and [MsQuic](https://github.com/microsoft/msquic/blob/v2.2.0/THIRD-PARTY-NOTICES) releases. Microsoft redistributables retain their own vendor terms. [Unreal Engine EULA](https://www.unrealengine.com/eula/unreal)
