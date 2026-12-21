# AllGarages99 source (v1.0.4)

allgarages.cpp is the full plugin source (v1.0.4). CMakeLists.txt expects MinHook at
../third_party/minhook and MSVC x64.

Built with Visual Studio 2022 BuildTools (MSBuild 17.14) x64 Release:
AllGarages99.asi 182784 bytes, SHA256 01799B3D9F3E1ED961DC455FEB546957E8C11E7C01BA492CB1AEA19EF52C4D78.

v1.0.4 adds the empty-card fix: hook the condition evaluator at larp-image+0xFCE80 and
force condition hash 0xC95E7E5E false, so gamemodes func_23B642 no longer appends an
_isEmpty=1 placeholder card (selecting it crashed at +0x22FA017).
v1.0.3 adds the 40 -> 400 registered-car limit hook and removes the experimental bypass.

See ../CHANGELOG.md for details and verified tests.