# AllGarages99 source (v1.0.3)

allgarages.cpp is the full plugin source (v1.0.3). CMakeLists.txt expects MinHook at
../third_party/minhook and MSVC x64.

Built with Visual Studio 2022 BuildTools (MSBuild 17.14) x64 Release:
AllGarages99.asi 182272 bytes, SHA256 E9C2EF87723BD300F640585CBA239A9D3C4FF5B5A4F569C60B30EC83220C88C9.

v1.0.3 adds the 40 -> 400 registered-car limit hook (`make car room`, larp-image+0x5D19040,
size-table entry 0xC5CAFB2C, capacity at room+0xC), raises the retained/detailed state
caps to 120, and drops the experimental _REMOVE_VEHICLE_CACHED_STATE bypass.

See ../CHANGELOG.md for the v1.0.3 fixes and verified 41-row / 99-row tests.
