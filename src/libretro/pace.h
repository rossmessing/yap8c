// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// How much sound each refresh gets. Screens are seldom exactly 60 Hz, and at 59.7 a game makes too little sound for the
// device. RetroArch and others stretch it. Players that know nothing of their reserve (MinUI) run dry and crackle, so for them it
// is stretched here, by how long refreshes really take. Times are in ms.
#pragma once
#include <algorithm>
#include <cmath>

class Pace {
    static constexpr double DUE = 1000. / 60, MOST = .015; // further off than that isn't a screen of about 60 Hz
    double m_last = -1, m_start = 0, m_stretch = 1, m_measured = 1;
    int m_count = 0, m_waits = 0, m_window = 60, m_easing = 0;
    bool m_known = false, m_off = false;
public:
    static constexpr int QUIET = 2; // refreshes of silence to begin with, as a reserve
    bool fill = false;              // to be sent before this refresh's sound
    double stretch() const { return m_stretch; }

    void begin(double now)
    {
        const double gap = now - m_last;
        fill = !m_off && (m_last < 0 || gap > 100); // at the start and after a pause
        if (m_last < 0 || gap < 8 || gap > 30) { m_start = now; m_count = m_waits = 0; } // a pause, a hitch or fast forward says nothing
        else if (++m_count == m_window) {
            const double ratio = (now - m_start) / (m_count * DUE);
            if (m_waits > m_count / 2) { m_off = true; m_stretch = 1; } // the sound sets the pace here, not the screen
            else if (!m_off) {
                if (m_waits) m_easing = 5; // the reserve is full: a little less for a while, as waiting could cost a picture
                else if (std::fabs(ratio - 1) > MOST) { m_measured = 1; m_known = false; }
                else { m_measured += (ratio - m_measured) * (m_known ? .25 : 1); m_known = true; }
                m_stretch = !m_known ? 1 : m_measured + (m_easing ? -.001 : .0002); // else a little more, so that it never runs out
                if (m_easing) --m_easing;
            }
            m_start = now; m_count = m_waits = 0; m_window = 240;
        }
        m_last = now;
    }
    void sent(double took) { if (took > 1.5) ++m_waits; } // the player held us up
};
