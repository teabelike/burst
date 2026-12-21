# BURST - stutter / glitch VST3

Hold TRIGGER: the last slice of audio (set by Trigger Rate, synced to host BPM) is frozen and repeated.

- CHAOS: random skipped repeats, shortened repeats, pitch jumps and pan scatter per repeat
- MIX: dry/wet
- SATURATION: tanh drive that heats up the longer you hold
- AUTO PAN: tempo-synced pan on the repeats (Smooth or Hard, Depth)
- RICOCHET: on release, repeats keep going, getting shorter and quieter over Ricochet Time
- PITCH DROP: repeats slow down (tape-stop style) the longer you hold

In FL Studio the Trigger is a normal parameter: right-click > Link to controller, or automate it.

## Build on Windows with no Visual Studio
1. Make a free GitHub repo and push this folder.
2. Actions tab > "Build Windows VST3" > download the Burst-VST3-Windows artifact.
3. Copy Burst.vst3 to C:\Program Files\Common Files\VST3\ and rescan plugins in FL.

## Build locally
Needs CMake and Visual Studio (C++ workload) or Xcode.
    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --target Burst_VST3
Edit COMPANY_NAME in CMakeLists.txt first.
