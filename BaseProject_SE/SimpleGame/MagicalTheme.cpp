#include "MagicalTheme.h"
#include "RenderProfiler.h"

bool MagicalTheme::UseBlender()
{
    static const bool enabled = RenderProfiler::Environment("GEMDOKA_USE_BLENDER") != "0";
    return enabled;
}
