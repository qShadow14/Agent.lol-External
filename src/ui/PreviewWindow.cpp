#include "PreviewWindow.hpp"

#include "GlbModel.hpp"
#include "Theme.hpp"
#include "../config/AimPoints.hpp"

#include <windows.h>
#include <windowsx.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

// Second top-level window, drawn with plain GDI: no second ImGui context or
// swapchain needed, and it can never affect the main render loop. It mirrors
// the ESP settings as a live sandbox scene with a small software-rendered 3D
// R6 character you can drag to rotate.

namespace UI::Preview
{
    namespace
    {
        struct V3 { float x, y, z; };

        HWND s_hwnd = nullptr;
        HWND s_main = nullptr;
        bool s_visible = false;

        // Open/close animation state for the preview window.
        // kAnimNone: no animation running.
        // kAnimOpen: animating the window opening up (grows 0 -> full).
        // kAnimClose: animating the window closing up (shrinks full -> 0).
        enum AnimState { kAnimNone = 0, kAnimOpen = 1, kAnimClose = 2 };
        int    s_anim = kAnimNone;
        int    s_animStart = 0;
        constexpr int kAnimMs = 250;

        constexpr int kWidth = 230;
        constexpr int kGap = 10;

        WNDPROC s_mainProc = nullptr;

        HFONT s_fSmall = nullptr;
        HFONT s_fSemi = nullptr;
        HFONT s_fTitle = nullptr;

        AppConfig s_cfg; // copy of the working config used for painting
        Glb::Model s_espModel; // R6 mesh from assets/Roblox.glb (may be empty)
        Glb::Model s_aimModel; // pose from assets/Aimbot.glb (may be empty)
        Glb::Model s_model;    // active copy rendered for the current mode
        int  s_mode = 0;       // 0 = ESP sandbox, 1 = aim target sandbox

        // Indices into s_model.parts for the exact overlays (-1 = absent).
        int s_headPart = -1, s_torsoPart = -1;
        int s_leftArmPart = -1, s_rightArmPart = -1;
        int s_leftLegPart = -1, s_rightLegPart = -1;

        // Aim target points in model space + their last projected positions.
        V3    s_aimPoints[AimPoints::Count];
        POINT s_pointPos[AimPoints::Count];
        int   s_pendingPoint = -1;  // set by a click, applied on the next Update

        // Click vs drag tracking for the aim point selection.
        POINT s_downPos{ 0, 0 };
        bool  s_dragMoved = false;
        int   s_hitCandidate = -1;

        // Character orbit (dragged in the preview window).
        float s_yaw = -0.5f;
        float s_pitch = 0.10f;
        bool  s_dragging = false;
        POINT s_lastMouse{ 0, 0 };

        const wchar_t* kClass = L"agentlol_preview";

        // Keeps the same rounded corners as the main window.
        void ApplyRegion(HWND hwnd)
        {
            RECT rc;
            GetClientRect(hwnd, &rc);
            if (rc.right <= 0 || rc.bottom <= 0)
                return;
            HRGN region = CreateRoundRectRgn(0, 0, rc.right + 1, rc.bottom + 1, 22, 22);
            SetWindowRgn(hwnd, region, TRUE); // window owns the region now
        }

        // Glue the preview to the main window: called synchronously from the
        // main window's WM_WINDOWPOSCHANGED, so both move in the same tick.
        void SyncToMain()
        {
            if (!s_hwnd || !s_main)
                return;
            RECT mr;
            GetWindowRect(s_main, &mr);
            SetWindowPos(s_hwnd, s_main, mr.right + kGap, mr.top, kWidth,
                         mr.bottom - mr.top, SWP_NOACTIVATE);
        }

        // Smoothstep (ease in-out) for the open/close animation progress.
        float SmoothStep(float t)
        {
            t = std::clamp(t, 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        }

        LRESULT CALLBACK MainSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
        {
            if (msg == WM_WINDOWPOSCHANGED)
                SyncToMain();
            return CallWindowProcW(s_mainProc, hwnd, msg, wParam, lParam);
        }

        COLORREF Ref(ImU32 c) { return RGB((c >> 0) & 0xFF, (c >> 8) & 0xFF, (c >> 16) & 0xFF); }

        ImU32 FromF(const float c[4])
        {
            return IM_COL32((int)std::clamp(c[0], 0.0f, 1.0f) * 255,
                            (int)std::clamp(c[1], 0.0f, 1.0f) * 255,
                            (int)std::clamp(c[2], 0.0f, 1.0f) * 255,
                            (int)std::clamp(c[3], 0.0f, 1.0f) * 255);
        }

        // Linear blend of two colors (GDI has no alpha fills).
        COLORREF Mix(COLORREF a, COLORREF b, float t)
        {
            auto ch = [&](int shift) {
                float x = (float)((a >> shift) & 0xFF);
                float y = (float)((b >> shift) & 0xFF);
                return std::clamp((int)(x * t + y * (1.0f - t)), 0, 255);
            };
            return RGB(ch(0), ch(8), ch(16));
        }

        void Fill(HDC dc, int x0, int y0, int x1, int y1, COLORREF c)
        {
            RECT r{ x0, y0, x1, y1 };
            HBRUSH b = CreateSolidBrush(c);
            ::FillRect(dc, &r, b);
            DeleteObject(b);
        }

        void Frame(HDC dc, int x0, int y0, int x1, int y1, COLORREF c, int thick = 1)
        {
            HPEN pen = CreatePen(PS_SOLID, thick, c);
            HGDIOBJ op = SelectObject(dc, pen);
            HGDIOBJ ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
            Rectangle(dc, x0, y0, x1, y1);
            SelectObject(dc, ob);
            SelectObject(dc, op);
            DeleteObject(pen);
        }

        void Line(HDC dc, int x0, int y0, int x1, int y1, COLORREF c, int thick = 1)
        {
            HPEN pen = CreatePen(PS_SOLID, thick, c);
            HGDIOBJ op = SelectObject(dc, pen);
            MoveToEx(dc, x0, y0, nullptr);
            LineTo(dc, x1, y1);
            SelectObject(dc, op);
            DeleteObject(pen);
        }

        void Circle(HDC dc, int cx, int cy, int r, COLORREF c, int thick = 1, bool filled = false)
        {
            HPEN pen = CreatePen(PS_SOLID, thick, c);
            HGDIOBJ op = SelectObject(dc, pen);
            HGDIOBJ ob = SelectObject(dc, filled ? (HGDIOBJ)CreateSolidBrush(c) : GetStockObject(NULL_BRUSH));
            Ellipse(dc, cx - r, cy - r, cx + r, cy + r);
            if (filled)
                DeleteObject(ob);
            SelectObject(dc, ob);
            SelectObject(dc, op);
            DeleteObject(pen);
        }

        void Text(HDC dc, HFONT font, int x, int y, COLORREF c, const char* str)
        {
            HGDIOBJ of = SelectObject(dc, font);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, c);
            ::TextOutA(dc, x, y, str, (int)std::strlen(str));
            SelectObject(dc, of);
        }

        int TextWidth(HDC dc, HFONT font, const char* str)
        {
            HGDIOBJ of = SelectObject(dc, font);
            SIZE sz{};
            GetTextExtentPoint32A(dc, str, (int)std::strlen(str), &sz);
            SelectObject(dc, of);
            return sz.cx;
        }

        // ---- Tiny software 3D renderer -----------------------------------
        // The R6 body is six boxes; project them with yaw/pitch, shade each
        // face by its normal and paint back to front (painter's algorithm).
        V3 Rotate(V3 p, float yaw, float pitch)
        {
            const float c = std::cos(yaw), s = std::sin(yaw);
            const V3 q{ p.x * c + p.z * s, p.y, -p.x * s + p.z * c };
            const float c2 = std::cos(pitch), s2 = std::sin(pitch);
            return { q.x, q.y * c2 - q.z * s2, q.y * s2 + q.z * c2 };
        }

        POINT Project(V3 p, float ox, float oy, float scale)
        {
            const float persp = 1.0f / (1.0f + p.z * 0.045f);
            return { (LONG)std::lround(ox + p.x * scale * persp),
                     (LONG)std::lround(oy - p.y * scale * persp) };
        }

        struct FaceQuad
        {
            POINT q[4];
            int   n;
            float depth;
            int   shade;
        };

        struct Bounds { int x0, y0, x1, y1; };

        void BuildCharacterFaces(std::vector<FaceQuad>& faces, Bounds& out,
                                 float ox, float oy, float H, float yaw, float pitch)
        {
            const float scale = H / 5.2f;
            struct Part { V3 mn, mx; };
            // Classic R6 proportions in studs, y up, centred on the body.
            const Part parts[] = {
                { { -1.0f, -2.6f, -0.5f }, {  0.0f, -0.6f, 0.5f } }, // left leg
                { {  0.0f, -2.6f, -0.5f }, {  1.0f, -0.6f, 0.5f } }, // right leg
                { { -1.0f, -0.6f, -0.5f }, {  1.0f,  1.4f, 0.5f } }, // torso
                { { -2.0f, -0.6f, -0.5f }, { -1.0f,  1.4f, 0.5f } }, // left arm
                { {  1.0f, -0.6f, -0.5f }, {  2.0f,  1.4f, 0.5f } }, // right arm
                { { -0.6f,  1.4f, -0.6f }, {  0.6f,  2.6f, 0.6f } }, // head
            };
            static const int faceIdx[6][4] = {
                { 0, 2, 6, 4 }, { 1, 5, 7, 3 }, { 0, 4, 5, 1 },
                { 2, 3, 7, 6 }, { 0, 1, 3, 2 }, { 4, 6, 7, 5 },
            };
            static const V3 faceN[6] = {
                { -1, 0, 0 }, { 1, 0, 0 }, { 0, -1, 0 },
                { 0, 1, 0 }, { 0, 0, -1 }, { 0, 0, 1 },
            };

            out = Bounds{ 1 << 30, 1 << 30, -(1 << 30), -(1 << 30) };

            for (const Part& part : parts)
            {
                POINT pts[8];
                float depth[8];
                for (int i = 0; i < 8; ++i)
                {
                    V3 corner{ (i & 1) ? part.mx.x : part.mn.x,
                               (i & 2) ? part.mx.y : part.mn.y,
                               (i & 4) ? part.mx.z : part.mn.z };
                    V3 rot = Rotate(corner, yaw, pitch);
                    pts[i] = Project(rot, ox, oy, scale);
                    depth[i] = rot.z;
                    out.x0 = std::min(out.x0, (int)pts[i].x);
                    out.y0 = std::min(out.y0, (int)pts[i].y);
                    out.x1 = std::max(out.x1, (int)pts[i].x);
                    out.y1 = std::max(out.y1, (int)pts[i].y);
                }
                for (int f = 0; f < 6; ++f)
                {
                    FaceQuad fq;
                    fq.n = 4;
                    fq.depth = 0.0f;
                    for (int k = 0; k < 4; ++k)
                    {
                        fq.q[k] = pts[faceIdx[f][k]];
                        fq.depth += depth[faceIdx[f][k]];
                    }
                    fq.depth /= 4.0f;
                    const V3 n = Rotate(faceN[f], yaw, pitch);
                    float lam = n.x * 0.35f + n.y * 0.50f - n.z * 0.75f;
                    lam = std::clamp(lam * 0.5f + 0.5f, 0.0f, 1.0f);
                    fq.shade = (int)(62.0f + 115.0f * lam);
                    faces.push_back(fq);
                }
            }

            std::sort(faces.begin(), faces.end(),
                      [](const FaceQuad& a, const FaceQuad& b) { return a.depth > b.depth; });
        }

        // Projects the loaded GLB triangle soup (same orbit + perspective).
        // partBounds receives the projected bounds of every body part.
        void BuildModelFaces(std::vector<FaceQuad>& faces, Bounds& out,
                             std::vector<Bounds>& partBounds,
                             float ox, float oy, float H, float yaw, float pitch)
        {
            const float scale = H / 5.2f;
            const size_t vcount = s_model.positions.size() / 3;
            std::vector<V3> rot(vcount);
            std::vector<POINT> proj(vcount);
            std::vector<float> zs(vcount);
            out = Bounds{ 1 << 30, 1 << 30, -(1 << 30), -(1 << 30) };
            for (size_t i = 0; i < vcount; ++i)
            {
                V3 v{ s_model.positions[i * 3], s_model.positions[i * 3 + 1], s_model.positions[i * 3 + 2] };
                rot[i] = Rotate(v, yaw, pitch);
                proj[i] = Project(rot[i], ox, oy, scale);
                zs[i] = rot[i].z;
                out.x0 = std::min(out.x0, (int)proj[i].x);
                out.y0 = std::min(out.y0, (int)proj[i].y);
                out.x1 = std::max(out.x1, (int)proj[i].x);
                out.y1 = std::max(out.y1, (int)proj[i].y);
            }

            // Exact projected bounds per body part.
            const Bounds empty{ 1 << 30, 1 << 30, -(1 << 30), -(1 << 30) };
            partBounds.assign(s_model.parts.size(), empty);
            for (size_t pi = 0; pi < s_model.parts.size(); ++pi)
            {
                const Glb::Part& part = s_model.parts[pi];
                Bounds& bb = partBounds[pi];
                for (size_t i = part.firstVertex;
                     i < part.firstVertex + part.vertexCount && i < vcount; ++i)
                {
                    bb.x0 = std::min(bb.x0, (int)proj[i].x);
                    bb.y0 = std::min(bb.y0, (int)proj[i].y);
                    bb.x1 = std::max(bb.x1, (int)proj[i].x);
                    bb.y1 = std::max(bb.y1, (int)proj[i].y);
                }
            }
            for (size_t t = 0; t + 2 < s_model.indices.size(); t += 3)
            {
                const uint32_t a = s_model.indices[t];
                const uint32_t b = s_model.indices[t + 1];
                const uint32_t c = s_model.indices[t + 2];
                FaceQuad fq;
                fq.n = 3;
                fq.q[0] = proj[a];
                fq.q[1] = proj[b];
                fq.q[2] = proj[c];
                fq.depth = (zs[a] + zs[b] + zs[c]) / 3.0f;

                const V3 e1{ rot[b].x - rot[a].x, rot[b].y - rot[a].y, rot[b].z - rot[a].z };
                const V3 e2{ rot[c].x - rot[a].x, rot[c].y - rot[a].y, rot[c].z - rot[a].z };
                const V3 nrm{ e1.y * e2.z - e1.z * e2.y,
                              e1.z * e2.x - e1.x * e2.z,
                              e1.x * e2.y - e1.y * e2.x };
                const float len = std::sqrt(nrm.x * nrm.x + nrm.y * nrm.y + nrm.z * nrm.z);
                float lam = len > 1e-6f
                    ? (nrm.x * 0.35f + nrm.y * 0.50f - nrm.z * 0.75f) / len
                    : 0.0f;
                lam = std::clamp(std::fabs(lam) * 0.5f + 0.5f, 0.0f, 1.0f);
                fq.shade = (int)(62.0f + 115.0f * lam);
                faces.push_back(fq);
            }
            std::sort(faces.begin(), faces.end(),
                      [](const FaceQuad& a, const FaceQuad& b) { return a.depth > b.depth; });
        }

        std::string ExeDir()
        {
            char buf[MAX_PATH];
            DWORD len = GetModuleFileNameA(nullptr, buf, MAX_PATH);
            std::string path(buf, len);
            size_t slash = path.find_last_of("\\/");
            return slash == std::string::npos ? std::string(".") : path.substr(0, slash);
        }

        void NormalizeModel(Glb::Model& m)
        {
            float mn[3] = { 1e30f, 1e30f, 1e30f };
            float mx[3] = { -1e30f, -1e30f, -1e30f };
            for (size_t i = 0; i + 2 < m.positions.size(); i += 3)
                for (int a = 0; a < 3; ++a)
                {
                    mn[a] = std::min(mn[a], m.positions[i + a]);
                    mx[a] = std::max(mx[a], m.positions[i + a]);
                }
            const float height = std::max(mx[1] - mn[1], 1e-3f);
            const float k = 5.2f / height;
            const float centerX = (mn[0] + mx[0]) * 0.5f;
            const float centerZ = (mn[2] + mx[2]) * 0.5f;
            for (size_t i = 0; i + 2 < m.positions.size(); i += 3)
            {
                m.positions[i]     = (m.positions[i]     - centerX) * k;
                m.positions[i + 1] = (m.positions[i + 1] - mn[1]) * k - 2.6f;
                m.positions[i + 2] = (m.positions[i + 2] - centerZ) * k;
            }
        }

        // Loads one character GLB and normalizes it to the shared 5.2-stud space.
        bool LoadModel(const char* file, Glb::Model& out)
        {
            if (!Glb::LoadFromFile(ExeDir() + "\\assets\\" + file, out))
                return false;
            if (out.indices.size() / 3 > 20000)
            {
                out.Clear();
                return false;
            }
            NormalizeModel(out);
            return true;
        }

        // Maps body parts by name for any model (sets the active part indices).
        void MapParts(const Glb::Model& m)
        {
            s_headPart = s_torsoPart = -1;
            s_leftArmPart = s_rightArmPart = -1;
            s_leftLegPart = s_rightLegPart = -1;
            for (int i = 0; i < (int)m.parts.size(); ++i)
            {
                std::string n = m.parts[i].name;
                for (char& ch : n)
                    ch = (char)std::tolower((unsigned char)ch);
                if (n.find("head") != std::string::npos) s_headPart = i;
                else if (n.find("torso") != std::string::npos) s_torsoPart = i;
                else if (n.find("arm") != std::string::npos)
                {
                    if (n.find("left") != std::string::npos) s_leftArmPart = i;
                    else s_rightArmPart = i;
                }
                else if (n.find("leg") != std::string::npos)
                {
                    if (n.find("left") != std::string::npos) s_leftLegPart = i;
                    else s_rightLegPart = i;
                }
            }
        }

        void UseMode(int mode)
        {
            s_mode = mode;
            s_model = mode == 1 ? s_aimModel : s_espModel;
            MapParts(s_model);
        }

        // 3D bounds of one body part.
        struct PartBox
        {
            V3 mn{ 1e30f, 1e30f, 1e30f };
            V3 mx{ -1e30f, -1e30f, -1e30f };
            bool valid = false;
        };

        PartBox PartBoundsOf(const Glb::Model& m, int partIndex)
        {
            PartBox pb;
            if (partIndex < 0 || partIndex >= (int)m.parts.size())
                return pb;
            const Glb::Part& part = m.parts[partIndex];
            for (size_t i = part.firstVertex; i < part.firstVertex + part.vertexCount; ++i)
            {
                if (i * 3 + 2 >= m.positions.size())
                    break;
                pb.valid = true;
                pb.mn.x = std::min(pb.mn.x, m.positions[i * 3]);
                pb.mn.y = std::min(pb.mn.y, m.positions[i * 3 + 1]);
                pb.mn.z = std::min(pb.mn.z, m.positions[i * 3 + 2]);
                pb.mx.x = std::max(pb.mx.x, m.positions[i * 3]);
                pb.mx.y = std::max(pb.mx.y, m.positions[i * 3 + 1]);
                pb.mx.z = std::max(pb.mx.z, m.positions[i * 3 + 2]);
            }
            return pb;
        }

        // Aim target points (head, neck, chest, center, pelvis, limbs, hands,
        // feet) derived from the Aimbot rig's body parts.
        void BuildAimPoints()
        {
            MapParts(s_aimModel);
            const PartBox head = PartBoundsOf(s_aimModel, s_headPart);
            const PartBox torso = PartBoundsOf(s_aimModel, s_torsoPart);
            const PartBox lArm = PartBoundsOf(s_aimModel, s_leftArmPart);
            const PartBox rArm = PartBoundsOf(s_aimModel, s_rightArmPart);
            const PartBox lLeg = PartBoundsOf(s_aimModel, s_leftLegPart);
            const PartBox rLeg = PartBoundsOf(s_aimModel, s_rightLegPart);
            MapParts(s_model); // restore the active mapping

            auto mid = [](const PartBox& b) {
                return V3{ (b.mn.x + b.mx.x) * 0.5f, (b.mn.y + b.mx.y) * 0.5f, (b.mn.z + b.mx.z) * 0.5f };
            };
            if (head.valid)
                s_aimPoints[AimPoints::Head] = mid(head);
            if (torso.valid)
            {
                const V3 c = mid(torso);
                s_aimPoints[AimPoints::Neck] = V3{ c.x, torso.mx.y, c.z };
                s_aimPoints[AimPoints::Chest] = V3{ c.x, torso.mn.y + (torso.mx.y - torso.mn.y) * 0.7f, c.z };
                s_aimPoints[AimPoints::Center] = c;
                s_aimPoints[AimPoints::Pelvis] = V3{ c.x, torso.mn.y, c.z };
            }
            auto limb = [&](const PartBox& b, int centerIdx, int endIdx) {
                if (!b.valid)
                    return;
                const V3 c = mid(b);
                s_aimPoints[centerIdx] = c;
                s_aimPoints[endIdx] = V3{ c.x, b.mn.y, c.z }; // hands/feet at the bottom
            };
            limb(lArm, AimPoints::LeftArm, AimPoints::LeftHand);
            limb(rArm, AimPoints::RightArm, AimPoints::RightHand);
            limb(lLeg, AimPoints::LeftLeg, AimPoints::LeftFoot);
            limb(rLeg, AimPoints::RightLeg, AimPoints::RightFoot);
        }

        void LoadCharacterModels()
        {
            if (!LoadModel("Roblox.glb", s_espModel))
                s_espModel.Clear();
            if (!LoadModel("Aimbot.glb", s_aimModel))
                s_aimModel = s_espModel; // fall back to the ESP rig
            UseMode(0);
            BuildAimPoints();
        }

        void DrawFaces(HDC dc, const std::vector<FaceQuad>& faces)        {
            HGDIOBJ op = SelectObject(dc, GetStockObject(NULL_PEN));
            for (const FaceQuad& fq : faces)
            {
                HBRUSH br = CreateSolidBrush(RGB(fq.shade, fq.shade, fq.shade));
                HGDIOBJ ob = SelectObject(dc, br);
                Polygon(dc, fq.q, fq.n);
                SelectObject(dc, ob);
                DeleteObject(br);
            }
            SelectObject(dc, op);
        }

        void DrawSkeleton3D(HDC dc, float ox, float oy, float H, float yaw, float pitch, COLORREF c)
        {
            const float scale = H / 5.2f;
            const V3 segs[][2] = {
                { { 0, 2.6f, 0 }, { 0, 1.4f, 0 } },     // head - neck
                { { 0, 1.4f, 0 }, { 0, -0.6f, 0 } },    // spine
                { { -1, 1.4f, 0 }, { 1, 1.4f, 0 } },    // shoulders
                { { -1, 1.4f, 0 }, { -1.5f, -0.5f, 0 } },
                { { 1, 1.4f, 0 }, { 1.5f, -0.5f, 0 } },
                { { -0.5f, -0.6f, 0 }, { 0.5f, -0.6f, 0 } }, // hips
                { { -0.5f, -0.6f, 0 }, { -0.5f, -1.6f, 0 } },
                { { -0.5f, -1.6f, 0 }, { -0.5f, -2.6f, 0 } },
                { { 0.5f, -0.6f, 0 }, { 0.5f, -1.6f, 0 } },
                { { 0.5f, -1.6f, 0 }, { 0.5f, -2.6f, 0 } },
            };
            for (const auto& seg : segs)
            {
                POINT a = Project(Rotate(seg[0], yaw, pitch), ox, oy, scale);
                POINT b = Project(Rotate(seg[1], yaw, pitch), ox, oy, scale);
                Line(dc, a.x, a.y, b.x, b.y, c);
            }
            POINT hc = Project(Rotate(V3{ 0, 1.9f, 0 }, yaw, pitch), ox, oy, scale);
            Circle(dc, hc.x, hc.y, (int)(H * 0.07f), c);
        }

        // R6 skeleton shaped like a joint tree: head down through the torso,
        // branching out to the ends of the arms, then a short split at the
        // hips and down each leg.
        void DrawSkeletonExact(HDC dc, const std::vector<Bounds>& partBounds)
        {
            auto part = [&](int idx) -> const Bounds* {
                return (idx >= 0 && idx < (int)partBounds.size()) ? &partBounds[idx] : nullptr;
            };
            const Bounds* head = part(s_headPart);
            const Bounds* torso = part(s_torsoPart);
            const Bounds* lArm = part(s_leftArmPart);
            const Bounds* rArm = part(s_rightArmPart);
            const Bounds* lLeg = part(s_leftLegPart);
            const Bounds* rLeg = part(s_rightLegPart);
            if (!torso)
                return;

            const COLORREF c = Ref(FromF(s_cfg.espSkeletonColor));
            auto midX = [](const Bounds& b) { return (b.x0 + b.x1) / 2; };
            auto midY = [](const Bounds& b) { return (b.y0 + b.y1) / 2; };
            const int tx = midX(*torso);

            // Head down through the torso, stopping at the hips.
            if (head)
                Line(dc, midX(*head), midY(*head), tx, torso->y1, c);
            else
                Line(dc, tx, torso->y0, tx, torso->y1, c);

            // Arms: straight horizontal lines, then partway down to the hand.
            const int shoulderY = torso->y0 + (torso->y1 - torso->y0) / 5;
            auto armLines = [&](const Bounds& b) {
                const int x = midX(b);
                Line(dc, tx, shoulderY, x, shoulderY, c);
                Line(dc, x, shoulderY, x, shoulderY + (b.y1 - shoulderY) * 3 / 4, c);
            };
            if (lArm) armLines(*lArm);
            if (rArm) armLines(*rArm);

            // Hips: a bit to each side, then partway down the legs.
            auto legLines = [&](const Bounds& b) {
                const int x = midX(b);
                Line(dc, tx, torso->y1, x, torso->y1, c);
                Line(dc, x, torso->y1, x, torso->y1 + (b.y1 - torso->y1) * 3 / 4, c);
            };
            if (lLeg) legLines(*lLeg);
            if (rLeg) legLines(*rLeg);
        }

        void CornerBox(HDC dc, int x0, int y0, int x1, int y1, COLORREF c)
        {
            const int cl = (int)((x1 - x0) * 0.32f);
            const int ct = (int)((y1 - y0) * 0.18f);
            Line(dc, x0, y0, x0 + cl, y0, c, 2);
            Line(dc, x0, y0, x0, y0 + ct, c, 2);
            Line(dc, x1, y0, x1 - cl, y0, c, 2);
            Line(dc, x1, y0, x1, y0 + ct, c, 2);
            Line(dc, x0, y1, x0 + cl, y1, c, 2);
            Line(dc, x0, y1, x0, y1 - ct, c, 2);
            Line(dc, x1, y1, x1 - cl, y1, c, 2);
            Line(dc, x1, y1, x1, y1 - ct, c, 2);
        }

        // Aim target markers: one dot per point, the selected one highlighted.
        void DrawAimPoints(HDC dc, float ox, float oy, float H)
        {
            const float scale = H / 5.2f;
            const COLORREF dim = RGB(140, 140, 140);
            const COLORREF sel = RGB(255, 255, 255);
            for (int i = 0; i < AimPoints::Count; ++i)
            {
                const POINT pp = Project(Rotate(s_aimPoints[i], s_yaw, s_pitch), ox, oy, scale);
                s_pointPos[i] = pp;
                if (s_cfg.aimBone & (1u << i))
                {
                    Circle(dc, pp.x, pp.y, 6, sel, 2);
                    Circle(dc, pp.x, pp.y, 2, sel, 1, true);
                }
                else
                {
                    Circle(dc, pp.x, pp.y, 3, dim, 1);
                }
            }
        }

        void DrawScene(HDC dc, int w, int h)
        {
            const AppConfig& cfg = s_cfg;
            const Theme::Palette& p = Theme::GetPalette();

            Fill(dc, 0, 0, w, h, Ref(p.windowBg));
            Text(dc, s_fTitle, 12, 5, Ref(p.text), "Preview");
            Text(dc, s_fSmall, 12, 26, Ref(p.textSecondary),
                 s_mode == 1 ? "Aim sandbox - app only" : "ESP sandbox - app only");

            RECT sc{ 10, 44, w - 10, h - 10 };
            {
                HBRUSH bg = CreateSolidBrush(Ref(p.panelBg));
                HPEN bp = CreatePen(PS_SOLID, 1, Ref(p.border));
                HGDIOBJ ob = SelectObject(dc, bg);
                HGDIOBJ op = SelectObject(dc, bp);
                RoundRect(dc, sc.left, sc.top, sc.right, sc.bottom, 8, 8);
                SelectObject(dc, ob);
                SelectObject(dc, op);
                DeleteObject(bg);
                DeleteObject(bp);
            }

            const int sw = sc.right - sc.left;
            const int sh = sc.bottom - sc.top;

            const float distance = 24.0f;
            const float health = 62.0f;
            const char* name = "NovaZaid";
            const char* weapon = "SMG";

            const int H = std::min((int)(sh * 0.62f), 200);
            const float ox = (float)(sc.left + sw / 2);
            const float oy = (float)(sc.top + sh / 2);
            const int cx = (int)ox;
            const int groundY = (int)oy + H / 2;
            Line(dc, sc.left + 8, groundY, sc.right - 8, groundY, Ref(p.border));

            const bool inRange = distance <= cfg.espMaxDistance;

            // Project the 3D body once; the 2D overlays hug its bounds.
            std::vector<FaceQuad> bodyFaces;
            std::vector<Bounds> partBounds;
            Bounds pb;
            if (!s_model.indices.empty())
                BuildModelFaces(bodyFaces, pb, partBounds, ox, oy, (float)H, s_yaw, s_pitch);
            else
                BuildCharacterFaces(bodyFaces, pb, ox, oy, (float)H, s_yaw, s_pitch);

            const int bx0 = pb.x0 - 2;
            const int bx1 = pb.x1 + 2;
            const int by0 = pb.y0 - 2;
            const int by1 = pb.y1 + 2;

            // Tracer (behind everything). Exact: it ends on the head centre
            // when the model parts are known, else at the ground under feet.
            if (s_mode == 0 && cfg.espTracers && inRange)
            {
                int fromY = sc.bottom;
                if (cfg.espTracerOrigin == 1) fromY = (sc.top + sc.bottom) / 2;
                else if (cfg.espTracerOrigin == 2) fromY = sc.top;
                ImVec2 end((float)cx, (float)groundY);
                if (s_headPart >= 0 && s_headPart < (int)partBounds.size())
                    end = ImVec2((partBounds[s_headPart].x0 + partBounds[s_headPart].x1) * 0.5f,
                                 (partBounds[s_headPart].y0 + partBounds[s_headPart].y1) * 0.5f);
                Line(dc, sc.left + sw / 2, fromY, (int)end.x, (int)end.y,
                     Ref(FromF(cfg.espTracerColor)));
            }

            // Chams wash behind the character.
            if (s_mode == 0 && cfg.chamsEnabled && inRange)
            {
                COLORREF ch = Ref(FromF(cfg.chamsColor));
                if (cfg.chamsMaterial == 2) // wireframe
                    Frame(dc, bx0, by0, bx1, by1, ch, 2);
                else
                {
                    float glow = cfg.chamsMaterial == 1 ? 0.22f : 0.45f;
                    Fill(dc, bx0 - 4, by0 - 4, bx1 + 4, by1 + 4, Mix(ch, Ref(p.panelBg), glow * 0.4f));
                    Fill(dc, bx0, by0, bx1, by1, Mix(ch, Ref(p.panelBg), glow));
                }
            }

            DrawFaces(dc, bodyFaces);

            if (s_mode == 0 && cfg.espSkeleton && inRange)
            {
                if (!partBounds.empty())
                    DrawSkeletonExact(dc, partBounds);
                else
                    DrawSkeleton3D(dc, ox, oy, (float)H, s_yaw, s_pitch, RGB(235, 235, 235));
            }

            if (s_mode == 1)
                DrawAimPoints(dc, ox, oy, (float)H);

            if (s_mode == 0)
            {
            // Box styles.
            if (cfg.espBoxes && inRange)
            {
                COLORREF bc = Ref(FromF(cfg.espBoxColor));
                if (cfg.espBoxStyle == 0) // 2D
                {
                    if (cfg.espBoxOutline)
                        Frame(dc, bx0 - 1, by0 - 1, bx1 + 1, by1 + 1, RGB(10, 10, 10), 2);
                    Frame(dc, bx0, by0, bx1, by1, bc);
                }
                else if (cfg.espBoxStyle == 1) // 3D
                {
                    const int off = std::max(3, H / 22);
                    Frame(dc, bx0, by0, bx1, by1, bc);
                    Frame(dc, bx0 + off, by0 - off, bx1 + off, by1 - off, bc);
                    Line(dc, bx0, by0, bx0 + off, by0 - off, bc);
                    Line(dc, bx1, by0, bx1 + off, by0 - off, bc);
                    Line(dc, bx0, by1, bx0 + off, by1 - off, bc);
                    Line(dc, bx1, by1, bx1 + off, by1 - off, bc);
                }
                else
                {
                    CornerBox(dc, bx0, by0, bx1, by1, bc);
                }
            }

            // Health bar.
            if (cfg.espHealthBar && inRange)
            {
                const int bh = (int)((by1 - by0) * (health / 100.0f));
                Fill(dc, bx0 - 7, by0, bx0 - 4, by1, RGB(15, 15, 15));
                Fill(dc, bx0 - 7, by1 - bh, bx0 - 4, by1, Ref(FromF(cfg.espHealthColor)));
            }

            // Labels.
            char buf[64];
            int labelY = by0 - 16;
            if (cfg.espDistance && inRange)
            {
                std::snprintf(buf, sizeof(buf), "%.1f m", distance);
                Text(dc, s_fSmall, cx - TextWidth(dc, s_fSmall, buf) / 2, labelY,
                     Ref(p.textSecondary), buf);
                labelY -= 13;
            }
            if (cfg.espNames && inRange)
                Text(dc, s_fSmall, cx - TextWidth(dc, s_fSmall, name) / 2, labelY, Ref(p.text), name);
            if (cfg.espWeapon && inRange)
                Text(dc, s_fSmall, cx - TextWidth(dc, s_fSmall, weapon) / 2, by1 + 4,
                     Ref(p.textSecondary), weapon);

            if (cfg.damageNumbers && inRange)
                Text(dc, s_fSmall, cx + (int)(H * 0.18f), by0 + (int)(H * 0.22f),
                     RGB(235, 235, 235), "37");

            // Crosshair + FOV circle at the scene centre.
            const int ccx = sc.left + sw / 2;
            const int ccy = sc.top + sh / 2;
            if (cfg.fovCircle)
            {
                int r = std::clamp((int)(cfg.fovCircleRadius * 0.35f), 8,
                                   std::min(sw, sh) / 2 - 4);
                Circle(dc, ccx, ccy, r, Mix(Ref(FromF(cfg.fovCircleColor)), Ref(p.windowBg), 0.8f));
            }
            if (cfg.crosshairEnabled)
            {
                COLORREF cc = Ref(FromF(cfg.crosshairColor));
                if (cfg.crosshairStyle == 0) // cross
                {
                    Line(dc, ccx - 7, ccy, ccx - 2, ccy, cc);
                    Line(dc, ccx + 2, ccy, ccx + 7, ccy, cc);
                    Line(dc, ccx, ccy - 7, ccx, ccy - 2, cc);
                    Line(dc, ccx, ccy + 2, ccx, ccy + 7, cc);
                }
                else if (cfg.crosshairStyle == 1) // dot
                    Circle(dc, ccx, ccy, 2, cc, 1, true);
                else
                    Circle(dc, ccx, ccy, 6, cc);
            }
            if (cfg.hitMarker)
            {
                COLORREF hm = RGB(255, 255, 255);
                Line(dc, ccx + 4, ccy + 4, ccx + 9, ccy + 9, hm);
                Line(dc, ccx - 4, ccy + 4, ccx - 9, ccy + 9, hm);
                Line(dc, ccx + 4, ccy - 4, ccx + 9, ccy - 9, hm);
                Line(dc, ccx - 4, ccy - 4, ccx - 9, ccy - 9, hm);
            }

            // Loot marker on the ground.
            if (cfg.lootEnabled && inRange)
            {
                COLORREF lc = Ref(FromF(cfg.lootColor));
                const int lx = sc.left + 16;
                Frame(dc, lx, groundY - 10, lx + 10, groundY, lc);
                Text(dc, s_fSmall, lx + 14, groundY - 14, lc, "Ammo");
            }

            if (!inRange)
                Text(dc, s_fSmall, sc.left + 10, sc.top + 8, Ref(p.textDisabled), "Out of range");
            }

            // Interaction hint / selected aim targets.
            if (s_mode == 1)
            {
                char tbuf[64] = "Targets: None";
                int selected = 0, first = -1;
                for (int i = 0; i < AimPoints::Count; ++i)
                    if (s_cfg.aimBone & (1u << i))
                    {
                        if (first < 0)
                            first = i;
                        ++selected;
                    }
                if (selected == 1)
                    std::snprintf(tbuf, sizeof(tbuf), "Target: %s", AimPoints::Name(first));
                else if (selected > 1)
                    std::snprintf(tbuf, sizeof(tbuf), "Targets: %s +%d", AimPoints::Name(first),
                                  selected - 1);
                Text(dc, s_fSmall, sc.left + sw / 2 - TextWidth(dc, s_fSmall, tbuf) / 2,
                     sc.bottom - 32, Ref(p.text), tbuf);
            }
            const char* hint = s_mode == 1 ? "Drag to rotate - click points" : "Drag to rotate";
            Text(dc, s_fSmall, sc.left + sw / 2 - TextWidth(dc, s_fSmall, hint) / 2,
                 sc.bottom - 16, Ref(p.textDisabled), hint);
        }

        void Paint(HDC target, int w, int h)
        {
            if (w <= 0 || h <= 0)
                return;
            HDC mem = CreateCompatibleDC(target);
            HBITMAP bmp = CreateCompatibleBitmap(target, w, h);
            HGDIOBJ old = SelectObject(mem, bmp);
            DrawScene(mem, w, h);
            BitBlt(target, 0, 0, w, h, mem, 0, 0, SRCCOPY);
            SelectObject(mem, old);
            DeleteObject(bmp);
            DeleteDC(mem);
        }

        LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
        {
            switch (msg)
            {
            case WM_ERASEBKGND:
                return 1;
            case WM_SIZE:
                ApplyRegion(hwnd);
                return 0;
            case WM_LBUTTONDOWN:
                SetCapture(hwnd);
                s_dragging = true;
                s_dragMoved = false;
                s_lastMouse.x = GET_X_LPARAM(lParam);
                s_lastMouse.y = GET_Y_LPARAM(lParam);
                s_downPos = s_lastMouse;
                s_hitCandidate = -1;
                if (s_mode == 1)
                {
                    // Nearest aim point under the press (a click, not a drag).
                    int bestD2 = 14 * 14;
                    for (int i = 0; i < AimPoints::Count; ++i)
                    {
                        const int dx = s_pointPos[i].x - s_downPos.x;
                        const int dy = s_pointPos[i].y - s_downPos.y;
                        const int d2 = dx * dx + dy * dy;
                        if (d2 <= bestD2)
                        {
                            bestD2 = d2;
                            s_hitCandidate = i;
                        }
                    }
                }
                return 0;
            case WM_MOUSEMOVE:
                if (s_dragging)
                {
                    const int mx = GET_X_LPARAM(lParam);
                    const int my = GET_Y_LPARAM(lParam);
                    if (std::abs(mx - s_downPos.x) + std::abs(my - s_downPos.y) > 4)
                        s_dragMoved = true;
                    s_yaw += (mx - s_lastMouse.x) * 0.012f;
                    s_pitch = std::clamp(s_pitch + (my - s_lastMouse.y) * 0.008f, -0.6f, 0.6f);
                    s_lastMouse.x = mx;
                    s_lastMouse.y = my;
                }
                return 0;
            case WM_LBUTTONUP:
                if (s_dragging)
                {
                    ReleaseCapture();
                    s_dragging = false;
                    if (!s_dragMoved && s_hitCandidate >= 0)
                        s_pendingPoint = s_hitCandidate;
                    s_hitCandidate = -1;
                }
                return 0;
            case WM_CLOSE:
                ShowWindow(hwnd, SW_HIDE);
                s_visible = false;
                return 0;
            case WM_PAINT:
            {
                PAINTSTRUCT ps;
                HDC dc = BeginPaint(hwnd, &ps);
                RECT rc;
                GetClientRect(hwnd, &rc);
                Paint(dc, rc.right, rc.bottom);
                EndPaint(hwnd, &ps);
                return 0;
            }
            default:
                break;
            }
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        }
    }

    void Initialize(void* mainHwnd)
    {
        s_main = (HWND)mainHwnd;

        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_CLASSDC;
        wc.lpfnWndProc = &WndProc;
        wc.hInstance = GetModuleHandle(nullptr);
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.lpszClassName = kClass;
        RegisterClassExW(&wc);

        RECT mr;
        GetWindowRect(s_main, &mr);
        s_hwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, kClass,
                                L"agent.lol preview", WS_POPUP,
                                mr.right + kGap, mr.top, kWidth, mr.bottom - mr.top,
                                nullptr, nullptr, wc.hInstance, nullptr);
        if (!s_hwnd)
            return;
        ApplyRegion(s_hwnd);

        // Follow every move/resize of the main window synchronously.
        s_mainProc = (WNDPROC)SetWindowLongPtrW(s_main, GWLP_WNDPROC, (LONG_PTR)&MainSubclassProc);

        auto makeFont = [](int px, int weight) {
            return CreateFontA(-px, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                               OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                               DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");
        };
        s_fSmall = makeFont(12, FW_NORMAL);
        s_fSemi = makeFont(12, FW_SEMIBOLD);
        s_fTitle = makeFont(15, FW_SEMIBOLD);

        LoadCharacterModels();
    }

    void Update(AppConfig& cfg, bool visible, int mode)
    {
        if (!s_hwnd)
            return;

        if (mode != s_mode)
            UseMode(mode);

        // A click on an aim point toggles that target.
        if (s_pendingPoint >= 0)
        {
            cfg.aimBone ^= (1u << s_pendingPoint);
            s_pendingPoint = -1;
        }

        // Track the requested visibility. Turning the preview on starts an
        // "open" animation; turning it off starts a "close" animation.
        if (visible != s_visible)
        {
            s_visible = visible;
            if (visible)
            {
                s_anim = kAnimOpen;
                s_animStart = GetTickCount();
            }
            else
            {
                s_anim = kAnimClose;
            }
        }

        // Advance the open/close animation (frame-rate independent, keyed
        // to wall-clock time so it looks smooth at any frame rate).
        bool  animating = false;
        float animT = 1.0f; // settled = 1
        if (s_anim == kAnimOpen || s_anim == kAnimClose)
        {
            DWORD now = GetTickCount();
            float elapsed = (now >= (DWORD)s_animStart) ? (float)(now - s_animStart) : 0.0f;
            float k = (elapsed >= (float)kAnimMs) ? 1.0f : elapsed / (float)kAnimMs;
            if (k < 0.0f) k = 0.0f;
            if (k > 1.0f) k = 1.0f;
            float t = SmoothStep(k);
            animT = (s_anim == kAnimOpen) ? t : 1.0f - t;
            animating = true;
            if (t >= 1.0f)
            {
                bool wasClose = (s_anim == kAnimClose);
                s_anim = kAnimNone;
                if (wasClose)
                    ShowWindow(s_hwnd, SW_HIDE);
            }
        }

        // Nothing to draw when hidden and not animating.
        if (!visible && !animating)
        {
            ShowWindow(s_hwnd, SW_HIDE);
            return;
        }

        s_cfg = cfg;

        // Target rect: glued to the main window (same top-left as before).
        RECT mr;
        GetWindowRect(s_main, &mr);
        const int tx = mr.right + kGap;
        const int ty = mr.top;
        const int tw = kWidth;
        const int th = mr.bottom - mr.top;

        int x = tx, y = ty, w = tw, h = th;
        if (animating)
        {
            // Open: the window opens up - it grows from nothing (0 -> full).
            // Close: the window closes up - it shrinks back to nothing.
            // x/y stay anchored at the target rect.
            w = (int)(tw * animT);
            h = (int)(th * animT);
        }

        // The window only becomes visible once it has a size, so the open
        // animation reveals it as it grows.
        if ((int)w > 0 && (int)h > 0 && !IsWindowVisible(s_hwnd))
            ShowWindow(s_hwnd, SW_SHOWNOACTIVATE);

        // Position/resize the window (animated, or aligned to the main window).
        SetWindowPos(s_hwnd, s_main, x, y, w, h, SWP_NOACTIVATE);

        InvalidateRect(s_hwnd, nullptr, FALSE);
        UpdateWindow(s_hwnd);
    }

    void Shutdown()
    {
        if (s_main && s_mainProc)
        {
            SetWindowLongPtrW(s_main, GWLP_WNDPROC, (LONG_PTR)s_mainProc);
            s_mainProc = nullptr;
        }
        if (s_hwnd)
        {
            DestroyWindow(s_hwnd);
            s_hwnd = nullptr;
        }
        if (s_fSmall) { DeleteObject(s_fSmall); s_fSmall = nullptr; }
        if (s_fSemi) { DeleteObject(s_fSemi); s_fSemi = nullptr; }
        if (s_fTitle) { DeleteObject(s_fTitle); s_fTitle = nullptr; }
        UnregisterClassW(kClass, GetModuleHandle(nullptr));
    }
}
