#include "Icons.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

// Lucide icons are stroke-only SVGs on a 24x24 grid. Each icon below is the
// official path data (https://github.com/lucide-icons/lucide) split per SVG
// element, with <circle> elements expressed as two-arc paths. A small SVG path
// flattener turns them into polylines which are stroked with ImDrawList.
namespace UI::Icons
{
    namespace
    {
        constexpr float kPi = 3.14159265358979f;

        using Stroke = std::vector<ImVec2>;
        using Strokes = std::vector<Stroke>;

        void Push(Stroke& s, ImVec2 p)
        {
            if (!s.empty() && s.back().x == p.x && s.back().y == p.y)
                return;
            s.push_back(p);
        }

        void FlattenCubic(Stroke& s, ImVec2 p0, ImVec2 c0, ImVec2 c1, ImVec2 p1)
        {
            const int steps = 24;
            for (int i = 1; i <= steps; ++i)
            {
                const float t = (float)i / steps;
                const float u = 1.0f - t;
                const float a = u * u * u, b = 3 * u * u * t, c = 3 * u * t * t, d = t * t * t;
                Push(s, ImVec2(a * p0.x + b * c0.x + c * c1.x + d * p1.x,
                               a * p0.y + b * c0.y + c * c1.y + d * p1.y));
            }
        }

        void FlattenQuad(Stroke& s, ImVec2 p0, ImVec2 c, ImVec2 p1)
        {
            const int steps = 16;
            for (int i = 1; i <= steps; ++i)
            {
                const float t = (float)i / steps;
                const float u = 1.0f - t;
                Push(s, ImVec2(u * u * p0.x + 2 * u * t * c.x + t * t * p1.x,
                               u * u * p0.y + 2 * u * t * c.y + t * t * p1.y));
            }
        }

        // Endpoint -> center parameterization per the SVG spec (F.6.5).
        void FlattenArc(Stroke& s, ImVec2 from, float rx, float ry, float rotDeg,
                        bool largeArc, bool sweep, ImVec2 to)
        {
            if (from.x == to.x && from.y == to.y)
                return; // per the SVG spec, an arc to the same point is omitted
            if (rx == 0.0f || ry == 0.0f)
            {
                Push(s, to);
                return;
            }
            rx = std::fabs(rx);
            ry = std::fabs(ry);
            const float phi = rotDeg * kPi / 180.0f;
            const float cosPhi = std::cos(phi), sinPhi = std::sin(phi);

            const float dx = (from.x - to.x) * 0.5f;
            const float dy = (from.y - to.y) * 0.5f;
            const float x1p =  cosPhi * dx + sinPhi * dy;
            const float y1p = -sinPhi * dx + cosPhi * dy;

            const float lambda = (x1p * x1p) / (rx * rx) + (y1p * y1p) / (ry * ry);
            if (lambda > 1.0f)
            {
                const float k = std::sqrt(lambda);
                rx *= k;
                ry *= k;
            }

            const float num = rx * rx * ry * ry - rx * rx * y1p * y1p - ry * ry * x1p * x1p;
            const float den = rx * rx * y1p * y1p + ry * ry * x1p * x1p;
            const float coef = (den > 0.0f ? std::sqrt(std::max(0.0f, num / den)) : 0.0f) *
                               (largeArc == sweep ? -1.0f : 1.0f);
            const float cxp =  coef * rx * y1p / ry;
            const float cyp = -coef * ry * x1p / rx;
            const float cx = cosPhi * cxp - sinPhi * cyp + (from.x + to.x) * 0.5f;
            const float cy = sinPhi * cxp + cosPhi * cyp + (from.y + to.y) * 0.5f;

            auto angle = [](float ux, float uy, float vx, float vy) {
                const float dot = ux * vx + uy * vy;
                const float len = std::sqrt((ux * ux + uy * uy) * (vx * vx + vy * vy));
                const float a = std::acos(len > 0.0f ? std::clamp(dot / len, -1.0f, 1.0f) : 1.0f);
                return (ux * vy - uy * vx < 0.0f) ? -a : a;
            };

            const float ux = (x1p - cxp) / rx, uy = (y1p - cyp) / ry;
            const float vx = (-x1p - cxp) / rx, vy = (-y1p - cyp) / ry;
            const float theta1 = angle(1.0f, 0.0f, ux, uy);
            float dTheta = angle(ux, uy, vx, vy);
            if (!sweep && dTheta > 0.0f) dTheta -= 2.0f * kPi;
            if (sweep && dTheta < 0.0f) dTheta += 2.0f * kPi;

            const int steps = std::max(6, (int)std::ceil(std::fabs(dTheta) / (kPi / 16.0f)));
            for (int i = 1; i <= steps; ++i)
            {
                const float th = theta1 + dTheta * ((float)i / steps);
                Push(s, ImVec2(cosPhi * rx * std::cos(th) - sinPhi * ry * std::sin(th) + cx,
                               sinPhi * rx * std::cos(th) + cosPhi * ry * std::sin(th) + cy));
            }
            if (!s.empty())
                s.back() = to; // land exactly on the endpoint
        }

        // Flattens one SVG path `d` string into the given stroke list.
        class PathParser
        {
        public:
            explicit PathParser(Strokes& out) : m_out(out) {}

            void Parse(const char* data)
            {
                m_p = data;
                m_cur = m_start = ImVec2(0.0f, 0.0f);
                m_failed = false;
                char cmd = 0;

                while (!m_failed)
                {
                    SkipSep();
                    if (*m_p == '\0')
                        break;
                    if (IsCmd(*m_p))
                        cmd = *m_p++;
                    else if (cmd == 0)
                        break;

                    const bool rel = cmd >= 'a';
                    switch (cmd >= 'a' ? cmd : char(cmd + ('a' - 'A')))
                    {
                    case 'm':
                    {
                        ImVec2 p = Point();
                        if (rel) { p.x += m_cur.x; p.y += m_cur.y; }
                        m_cur = m_start = p;
                        m_out.push_back(Stroke{ p });
                        m_afterClose = false;
                        m_lastCurve = 0;
                        cmd = rel ? 'l' : 'L';
                        break;
                    }
                    case 'l':
                    {
                        ImVec2 p = Point();
                        if (rel) { p.x += m_cur.x; p.y += m_cur.y; }
                        LineTo(p);
                        break;
                    }
                    case 'h':
                    {
                        const float x = Num();
                        LineTo(ImVec2(rel ? m_cur.x + x : x, m_cur.y));
                        break;
                    }
                    case 'v':
                    {
                        const float y = Num();
                        LineTo(ImVec2(m_cur.x, rel ? m_cur.y + y : y));
                        break;
                    }
                    case 'c':
                    {
                        ImVec2 c0 = Point(), c1 = Point(), p = Point();
                        if (rel)
                        {
                            c0.x += m_cur.x; c0.y += m_cur.y;
                            c1.x += m_cur.x; c1.y += m_cur.y;
                            p.x += m_cur.x;  p.y += m_cur.y;
                        }
                        FlattenCubic(Cur(), m_cur, c0, c1, p);
                        m_ctrl = c1;
                        m_cur = p;
                        m_lastCurve = 'c';
                        break;
                    }
                    case 's':
                    {
                        const ImVec2 c0 = (m_lastCurve == 'c' || m_lastCurve == 's')
                                              ? ImVec2(2 * m_cur.x - m_ctrl.x, 2 * m_cur.y - m_ctrl.y)
                                              : m_cur;
                        ImVec2 c1 = Point(), p = Point();
                        if (rel)
                        {
                            c1.x += m_cur.x; c1.y += m_cur.y;
                            p.x += m_cur.x;  p.y += m_cur.y;
                        }
                        FlattenCubic(Cur(), m_cur, c0, c1, p);
                        m_ctrl = c1;
                        m_cur = p;
                        m_lastCurve = 's';
                        break;
                    }
                    case 'q':
                    {
                        ImVec2 c = Point(), p = Point();
                        if (rel)
                        {
                            c.x += m_cur.x; c.y += m_cur.y;
                            p.x += m_cur.x; p.y += m_cur.y;
                        }
                        FlattenQuad(Cur(), m_cur, c, p);
                        m_ctrl = c;
                        m_cur = p;
                        m_lastCurve = 'q';
                        break;
                    }
                    case 't':
                    {
                        const ImVec2 c = (m_lastCurve == 'q' || m_lastCurve == 't')
                                             ? ImVec2(2 * m_cur.x - m_ctrl.x, 2 * m_cur.y - m_ctrl.y)
                                             : m_cur;
                        ImVec2 p = Point();
                        if (rel) { p.x += m_cur.x; p.y += m_cur.y; }
                        FlattenQuad(Cur(), m_cur, c, p);
                        m_ctrl = c;
                        m_cur = p;
                        m_lastCurve = 't';
                        break;
                    }
                    case 'a':
                    {
                        const float rx = Num(), ry = Num(), rot = Num();
                        const bool largeArc = Num() != 0.0f;
                        const bool sweep = Num() != 0.0f;
                        ImVec2 p = Point();
                        if (rel) { p.x += m_cur.x; p.y += m_cur.y; }
                        FlattenArc(Cur(), m_cur, rx, ry, rot, largeArc, sweep, p);
                        m_cur = p;
                        m_lastCurve = 0;
                        break;
                    }
                    case 'z':
                    {
                        if (!m_out.empty())
                            Push(m_out.back(), m_start);
                        m_cur = m_start;
                        m_afterClose = true;
                        m_lastCurve = 0;
                        cmd = 0;
                        break;
                    }
                    default:
                        cmd = 0;
                        break;
                    }
                }
            }

        private:
            const char* m_p = nullptr;
            Strokes& m_out;
            ImVec2 m_cur{}, m_start{}, m_ctrl{};
            char m_lastCurve = 0;
            bool m_afterClose = false;
            bool m_failed = false;

            static bool IsCmd(char c)
            {
                return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
            }

            void SkipSep()
            {
                while (*m_p == ' ' || *m_p == ',' || *m_p == '\t' ||
                       *m_p == '\n' || *m_p == '\r')
                    ++m_p;
            }

            float Num()
            {
                SkipSep();
                char* end = nullptr;
                const float v = std::strtof(m_p, &end);
                if (end == m_p)
                {
                    m_failed = true; // malformed data - stop instead of looping
                    return 0.0f;
                }
                m_p = end;
                return v;
            }

            // Reads one x/y pair. Explicit sequencing matters: ImVec2(Num(), Num())
            // would let the compiler evaluate the y argument first (MSVC does),
            // silently swapping coordinates.
            ImVec2 Point()
            {
                const float x = Num();
                const float y = Num();
                return ImVec2(x, y);
            }

            Stroke& Cur()
            {
                if (m_afterClose || m_out.empty())
                {
                    m_out.push_back(Stroke{ m_cur });
                    m_afterClose = false;
                }
                return m_out.back();
            }

            void LineTo(ImVec2 p)
            {
                Push(Cur(), p);
                m_cur = p;
                m_lastCurve = 0;
            }
        };

        // --- Lucide geometry -------------------------------------------------
        // One entry per SVG element. <circle cx cy r> is written as a two-arc
        // path, e.g. circle(12,12,3) => "M15 12a3 3 0 1 1-6 0a3 3 0 1 1 6 0".
        const char* kHouse[] = {
            "M15 21v-8a1 1 0 0 0-1-1h-4a1 1 0 0 0-1 1v8",
            "M3 10a2 2 0 0 1 .709-1.528l7-6a2 2 0 0 1 2.582 0l7 6A2 2 0 0 1 21 10v9a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z",
        };
        const char* kSwords[] = {
            "m13 19 6-6",
            "M14.5 17.5 3.586 6.586A2 2 0 0 1 3 5.172V3h2.172a2 2 0 0 1 1.414.586L17.5 14.5",
            "m14.828 6.172 2.586-2.586A2 2 0 0 1 18.828 3H21v2.172a2 2 0 0 1-.586 1.414l-2.586 2.586",
            "m16 16 4 4",
            "m19 21 2-2",
            "m5 14 4 4",
            "m5 21-2-2",
            "M7.5 16.5 4 20",
        };
        const char* kEye[] = {
            "M2.062 12.348a1 1 0 0 1 0-.696 10.75 10.75 0 0 1 19.876 0 1 1 0 0 1 0 .696 10.75 10.75 0 0 1-19.876 0",
            "M15 12a3 3 0 1 1-6 0a3 3 0 1 1 6 0",
        };
        const char* kMove[] = {
            "M12 2v20",
            "m15 19-3 3-3-3",
            "m19 9 3 3-3 3",
            "M2 12h20",
            "m5 9-3 3 3 3",
            "m9 5 3-3 3 3",
        };
        const char* kUsers[] = {
            "M16 21v-2a4 4 0 0 0-4-4H6a4 4 0 0 0-4 4v2",
            "M16 3.128a4 4 0 0 1 0 7.744",
            "M22 21v-2a4 4 0 0 0-3-3.87",
            "M13 7a4 4 0 1 1-8 0a4 4 0 1 1 8 0",
        };
        const char* kWrench[] = {
            "M14.7 6.3a1 1 0 0 0 0 1.4l1.6 1.6a1 1 0 0 0 1.4 0l3.106-3.105c.32-.322.863-.22.983.218a6 6 0 0 1-8.259 7.057l-7.91 7.91a1 1 0 0 1-2.999-3l7.91-7.91a6 6 0 0 1 7.057-8.259c.438.12.54.662.219.984z",
        };
        const char* kSettings[] = {
            "M9.671 4.136a2.34 2.34 0 0 1 4.659 0 2.34 2.34 0 0 0 3.319 1.915 2.34 2.34 0 0 1 2.33 4.033 2.34 2.34 0 0 0 0 3.831 2.34 2.34 0 0 1-2.33 4.033 2.34 2.34 0 0 0-3.319 1.915 2.34 2.34 0 0 1-4.659 0 2.34 2.34 0 0 0-3.32-1.915 2.34 2.34 0 0 1-2.33-4.033 2.34 2.34 0 0 0 0-3.831A2.34 2.34 0 0 1 6.35 6.051a2.34 2.34 0 0 0 3.319-1.915",
            "M15 12a3 3 0 1 1-6 0a3 3 0 1 1 6 0",
        };
        const char* kSlidersHorizontal[] = {
            "M10 5H3",
            "M12 19H3",
            "M14 3v4",
            "M16 17v4",
            "M21 12h-9",
            "M21 19h-5",
            "M21 5h-7",
            "M8 10v4",
            "M8 12H3",
        };
        const char* kTrash[] = {
            "M10 11v6",
            "M14 11v6",
            "M19 6v14a2 2 0 0 1-2 2H7a2 2 0 0 1-2-2V6",
            "M3 6h18",
            "M8 6V4a2 2 0 0 1 2-2h4a2 2 0 0 1 2 2v2",
        };

        struct IconDef
        {
            const char* const* elements;
            int count;
        };

        const IconDef kDefs[(int)Icon::Count] = {
            { kHouse,             IM_ARRAYSIZE(kHouse) },
            { kSwords,            IM_ARRAYSIZE(kSwords) },
            { kEye,               IM_ARRAYSIZE(kEye) },
            { kMove,              IM_ARRAYSIZE(kMove) },
            { kUsers,             IM_ARRAYSIZE(kUsers) },
            { kWrench,            IM_ARRAYSIZE(kWrench) },
            { kSettings,          IM_ARRAYSIZE(kSettings) },
            { kSlidersHorizontal, IM_ARRAYSIZE(kSlidersHorizontal) },
            { kTrash,             IM_ARRAYSIZE(kTrash) },
        };

        // Parsed lazily on first use, then reused for the rest of the session.
        const Strokes& GetStrokes(Icon icon)
        {
            static Strokes cache[(int)Icon::Count];
            static bool built[(int)Icon::Count] = {};
            const int idx = (int)icon;
            if (!built[idx])
            {
                built[idx] = true;
                const IconDef& def = kDefs[idx];
                PathParser parser(cache[idx]);
                for (int i = 0; i < def.count; ++i)
                    parser.Parse(def.elements[i]);
            }
            return cache[idx];
        }
    }

    void Draw(Icon icon, ImVec2 center, float size, ImU32 color, float strokeScale)
    {
        if (size <= 0.0f || (int)icon < 0 || (int)icon >= (int)Icon::Count)
            return;

        const Strokes& strokes = GetStrokes(icon);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float scale = size / 24.0f;
        const float thickness = std::max(1.0f, 2.0f * scale * strokeScale);
        const float capRadius = thickness * 0.5f;
        const ImVec2 origin(center.x - 12.0f * scale, center.y - 12.0f * scale);

        std::vector<ImVec2> pts;
        for (const Stroke& stroke : strokes)
        {
            if (stroke.size() < 2)
                continue;
            pts.clear();
            pts.reserve(stroke.size());
            for (const ImVec2& q : stroke)
                pts.push_back(ImVec2(origin.x + q.x * scale, origin.y + q.y * scale));

            dl->AddPolyline(pts.data(), (int)pts.size(), color, ImDrawFlags_None, thickness);
            // Lucide uses round caps.
            dl->AddCircleFilled(pts.front(), capRadius, color, 8);
            dl->AddCircleFilled(pts.back(), capRadius, color, 8);
        }
    }
}
