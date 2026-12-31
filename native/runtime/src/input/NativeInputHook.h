#pragma once

namespace astral_runtime::input {

// Installs the version-independent Minecraft JNI key callback hook exported by
// libminecraftpe.so. The hook only handles the Astral GUI hotkey and then
// forwards the event to Minecraft's original callback.
bool initialize();
void shutdown();

} // namespace astral_runtime::input
