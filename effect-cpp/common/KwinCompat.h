// KWin 6.6 (Kubuntu 26.04 LTS), KWin 6.7 (Plasma 6.7, e.g. Kubuntu 26.10) and KWin 6.8: the paint hooks returned void before 6.8 and
// bool after, and the geometry helpers returned QRectF instead of KWin::RectF. KIRI_KWIN_OLD is set by CMake.
//
// KWin 6.6 against 6.7: KIRI_KWIN_66 is set by CMake (and KIRI_KWIN_OLD with it). 6.6 passes the present time to
// prePaintScreen() and prePaintWindow() (6.7 dropped it for AnimationClock), has one current desktop for all screens
// (no per-screen desktops) and no wl_surface blur region on SurfaceInterface.
#pragma once
#include <QRectF>
#include <chrono>
#include "effect/effecthandler.h"
#include "virtualdesktops.h"

#ifdef KIRI_KWIN_66
// the extra prePaint parameter of KWin 6.6
// 6.6 adds "_core" to the name of a shader file itself (kiri_ring.vert is read as kiri_ring_core.vert), 6.7 reads the name as given
#define KIRI_SHADER_FILE(base, ext) QStringLiteral(base "." ext)
#define KIRI_PT_DECL , std::chrono::milliseconds presentTime
#define KIRI_PT_ARG , presentTime
#define KIRI_TICK(clock, data) (clock).tick(presentTime)

namespace KWin
{
// what 6.7's AnimationClock gives: the time since the last tick, from the present times 6.6 hands to prePaintScreen()
class AnimationClock
{
public:
    std::chrono::nanoseconds tick(std::chrono::milliseconds presentTime)
    {
        std::chrono::nanoseconds delta{0};
        if (m_valid && presentTime > m_last) {
            delta = std::chrono::duration_cast<std::chrono::nanoseconds>(presentTime - m_last);
        }
        if (!m_valid || presentTime > m_last) {
            m_last = presentTime;
        }
        m_valid = true;
        return delta;
    }
    void reset() { m_valid = false; }

private:
    std::chrono::milliseconds m_last{0};
    bool m_valid = false;
};
}

// 6.6 has one current desktop for every screen
inline KWin::VirtualDesktop *kiriCurrentDesktop(KWin::LogicalOutput *)
{
    return KWin::effects->currentDesktop();
}
inline void kiriSetCurrentDesktop(KWin::VirtualDesktop *desktop, KWin::LogicalOutput *)
{
    KWin::effects->setCurrentDesktop(desktop);
}
#else
#define KIRI_SHADER_FILE(base, ext) QStringLiteral(base "_core." ext)
#define KIRI_PT_DECL
#define KIRI_PT_ARG
#define KIRI_TICK(clock, data) (clock).tick((data).view)
inline KWin::VirtualDesktop *kiriCurrentDesktop(KWin::LogicalOutput *output)
{
    return KWin::effects->currentDesktop(output);
}
inline void kiriSetCurrentDesktop(KWin::VirtualDesktop *desktop, KWin::LogicalOutput *output)
{
    KWin::effects->setCurrentDesktop(desktop, output);
}
#endif

#ifdef KIRI_KWIN_OLD
#define KIRI_PAINT_RET void
#define KIRI_CALL(expr) ((expr), true)
#define KIRI_RET(v) return
template<typename R>
inline QRectF kiriScaled(const R &r, double s)
{
    return QRectF(r.x() * s, r.y() * s, r.width() * s, r.height() * s);
}
#else
#define KIRI_PAINT_RET bool
#define KIRI_CALL(expr) (expr)
#define KIRI_RET(v) return v
template<typename R>
inline auto kiriScaled(const R &r, double s)
{
    return r * s;
}
#endif

// a window KWin paints with no opacity at all (xwaylandvideobridge's): nothing to frame, shadow or hit-test, in the normal
// view and in the overview (issue 126)
inline bool kiriInvisible(const KWin::EffectWindow *w)
{
    return w->opacity() <= 0;
}
