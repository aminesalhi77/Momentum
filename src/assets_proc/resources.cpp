// src/assets_proc/resources.cpp — registers the big rendered-asset resources.
//
// They are linked from a static library through qt_add_big_resources, so nothing would otherwise
// reference their object files and the linker could drop them. Q_INIT_RESOURCE pulls them in.
#include <QtGlobal>

void momentumInitRenderedResources()
{
    static bool done = false;
    if (done) return;
    done = true;
#ifdef MOMENTUM_HAS_RIGCLIPS
    Q_INIT_RESOURCE(rigclips);
#endif
#ifdef MOMENTUM_HAS_RENDEREDART
    Q_INIT_RESOURCE(renderedart);
#endif
}
