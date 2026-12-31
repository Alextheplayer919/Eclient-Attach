#pragma once
// Android destroys and recreates the overlay GL context on pause/resume
// (process kept alive). Every adapter-side cache of GL object names must be
// forgotten so lazy-loading re-creates them in the new context. Deleting the
// stale names is pointless — the old context is already gone.
// Included after panel_gatyo.h in the adapter chain.
namespace astral_panel { static void resetGlObjects(); }
namespace astral_item_counter { static void astral_gl_reset_item_counter(); }
namespace astral_world_render { void hudImageReset(); }

inline void astral_gl_reset() {
    astral_panel::resetGlObjects();
    astral_item_counter::astral_gl_reset_item_counter();
    astral_world_render::hudImageReset();
}
