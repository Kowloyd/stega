# Working on STREGA TRIPLE

Polyphonic synth plugin. C++20, JUCE 8.0.9 (fetched by CMake), formats VST3 / AU (macOS) / Standalone.

## Build and test
    cmake -B build -DCMAKE_BUILD_TYPE=Release            # add -DSTREGA_JUCE_PATH=/path/to/JUCE when offline
    cmake --build build --config Release --parallel
    ctest --test-dir build -C Release --output-on-failure
    build/PluginTests_artefacts/Release/PluginTests shots # also writes pictures of every page (Linux: under xvfb-run)
Install for the user: configure with -DSTREGA_INSTALL_AFTER_BUILD=ON.

## Rules
- `Source/Parameters` is the only list of parameters. Never change an existing id. New ones may go anywhere in the enum: presets and DAW state store ids and choice names, not positions. Host automation also follows ids.
- Nothing under `Source/DSP` or `Source/Sequencer` may include JUCE.
- Audio callback: no allocation, no locks, no file access. EngineTests counts allocations.
- Every parameter needs a control in the GUI. PluginTests fails otherwise.
- Keep 16 independent voices; drones never use them. Exactly 200 factory presets with the category sizes in EngineTests.
- After a DSP change that affects loudness: run `PresetLab <dir>` and copy `<dir>/trims.txt` over `Source/Presets/FactoryTrims.inc`.
- The feedback loop must end in the bounded saturator before the write head (TimeExperiment::tick).
- GUI is laid out at 1400 x 950 and scaled as a whole. Colours and fonts only from `GUI/Theme`.
- Do not claim a format works before it was built and opened in a host. AU: `auval -v aumu Stt1 Strp`.
