#include "GlbModel.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <utility>

namespace UI::Glb
{
    namespace
    {
        // ---- Minimal JSON ------------------------------------------------
        struct JValue
        {
            enum Type { Null, Bool, Number, String, Array, Object } type = Null;
            double num = 0.0;
            std::string str;
            std::vector<JValue> arr;
            std::vector<std::pair<std::string, JValue>> obj;

            const JValue* Find(const char* key) const
            {
                for (const auto& kv : obj)
                    if (kv.first == key)
                        return &kv.second;
                return nullptr;
            }
            const JValue* At(size_t i) const { return i < arr.size() ? &arr[i] : nullptr; }
            size_t Count() const { return arr.size(); }
        };

        struct JsonParser
        {
            const char* p = nullptr;
            const char* end = nullptr;
            bool ok = true;

            void SkipWs()
            {
                while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r'))
                    ++p;
            }

            bool Literal(const char* lit)
            {
                size_t n = std::strlen(lit);
                if ((size_t)(end - p) < n || std::strncmp(p, lit, n) != 0)
                    return false;
                p += n;
                return true;
            }

            std::string ParseString()
            {
                std::string out;
                if (p >= end || *p != '"')
                {
                    ok = false;
                    return out;
                }
                ++p;
                while (p < end && *p != '"')
                {
                    if (*p == '\\' && p + 1 < end)
                    {
                        ++p;
                        switch (*p)
                        {
                        case 'n': out += '\n'; break;
                        case 't': out += '\t'; break;
                        case 'r': out += '\r'; break;
                        case 'b': out += '\b'; break;
                        case 'f': out += '\f'; break;
                        case 'u':
                            out += '?'; // unicode escapes not needed for keys we read
                            p += 4;
                            break;
                        default: out += *p; break;
                        }
                        ++p;
                    }
                    else
                        out += *p++;
                }
                if (p < end)
                    ++p;
                return out;
            }

            JValue ParseValue()
            {
                JValue v;
                SkipWs();
                if (p >= end)
                {
                    ok = false;
                    return v;
                }
                if (*p == '{')
                {
                    ++p;
                    v.type = JValue::Object;
                    SkipWs();
                    if (p < end && *p == '}')
                    {
                        ++p;
                        return v;
                    }
                    while (p < end && ok)
                    {
                        SkipWs();
                        std::string key = ParseString();
                        SkipWs();
                        if (p >= end || *p != ':')
                        {
                            ok = false;
                            break;
                        }
                        ++p;
                        v.obj.emplace_back(std::move(key), ParseValue());
                        SkipWs();
                        if (p < end && *p == ',') { ++p; continue; }
                        if (p < end && *p == '}') { ++p; break; }
                        ok = false;
                    }
                    return v;
                }
                if (*p == '[')
                {
                    ++p;
                    v.type = JValue::Array;
                    SkipWs();
                    if (p < end && *p == ']')
                    {
                        ++p;
                        return v;
                    }
                    while (p < end && ok)
                    {
                        v.arr.push_back(ParseValue());
                        SkipWs();
                        if (p < end && *p == ',') { ++p; continue; }
                        if (p < end && *p == ']') { ++p; break; }
                        ok = false;
                    }
                    return v;
                }
                if (*p == '"')
                {
                    v.type = JValue::String;
                    v.str = ParseString();
                    return v;
                }
                if (Literal("true")) { v.type = JValue::Bool; v.num = 1.0; return v; }
                if (Literal("false")) { v.type = JValue::Bool; return v; }
                if (Literal("null")) return v;

                char* numEnd = nullptr;
                v.num = std::strtod(p, &numEnd);
                if (numEnd == p)
                {
                    ok = false;
                    return v;
                }
                p = numEnd;
                v.type = JValue::Number;
                return v;
            }
        };

        // ---- GLB binary ---------------------------------------------------
        struct Blob { const uint8_t* data = nullptr; size_t size = 0; };

        bool ReadU32(const Blob& b, size_t off, uint32_t& out)
        {
            if (off + 4 > b.size)
                return false;
            std::memcpy(&out, b.data + off, 4);
            return true;
        }

        struct Mat4
        {
            // Column-major, matching glTF: m[col * 4 + row].
            float m[16];

            static Mat4 Identity()
            {
                Mat4 r{};
                r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f;
                return r;
            }
        };

        Mat4 Mul(const Mat4& a, const Mat4& b)
        {
            Mat4 r{};
            for (int c = 0; c < 4; ++c)
                for (int row = 0; row < 4; ++row)
                {
                    float s = 0.0f;
                    for (int k = 0; k < 4; ++k)
                        s += a.m[k * 4 + row] * b.m[c * 4 + k];
                    r.m[c * 4 + row] = s;
                }
            return r;
        }

        Mat4 NodeTransform(const JValue& node)
        {
            if (const JValue* mat = node.Find("matrix"))
            {
                Mat4 r{};
                for (int i = 0; i < 16 && i < (int)mat->Count(); ++i)
                    r.m[i] = (float)mat->At(i)->num;
                return r;
            }

            float tx = 0, ty = 0, tz = 0;
            float qx = 0, qy = 0, qz = 0, qw = 1;
            float sx = 1, sy = 1, sz = 1;
            if (const JValue* t = node.Find("translation"))
                if (t->Count() == 3)
                {
                    tx = (float)t->At(0)->num;
                    ty = (float)t->At(1)->num;
                    tz = (float)t->At(2)->num;
                }
            if (const JValue* q = node.Find("rotation"))
                if (q->Count() == 4)
                {
                    qx = (float)q->At(0)->num;
                    qy = (float)q->At(1)->num;
                    qz = (float)q->At(2)->num;
                    qw = (float)q->At(3)->num;
                }
            if (const JValue* s = node.Find("scale"))
                if (s->Count() == 3)
                {
                    sx = (float)s->At(0)->num;
                    sy = (float)s->At(1)->num;
                    sz = (float)s->At(2)->num;
                }

            Mat4 scale = Mat4::Identity();
            scale.m[0] = sx;
            scale.m[5] = sy;
            scale.m[10] = sz;

            Mat4 rot = Mat4::Identity();
            {
                float xx = qx * qx, yy = qy * qy, zz = qz * qz;
                float xy = qx * qy, xz = qx * qz, yz = qy * qz;
                float wx = qw * qx, wy = qw * qy, wz = qw * qz;
                rot.m[0] = 1 - 2 * (yy + zz); rot.m[1] = 2 * (xy + wz);     rot.m[2] = 2 * (xz - wy);
                rot.m[4] = 2 * (xy - wz);     rot.m[5] = 1 - 2 * (xx + zz); rot.m[6] = 2 * (yz + wx);
                rot.m[8] = 2 * (xz + wy);     rot.m[9] = 2 * (yz - wx);     rot.m[10] = 1 - 2 * (xx + yy);
            }

            Mat4 trans = Mat4::Identity();
            trans.m[12] = tx;
            trans.m[13] = ty;
            trans.m[14] = tz;

            return Mul(Mul(trans, rot), scale);
        }

        // Reads an accessor as float components (for POSITION) or as indices.
        bool AccessorData(const JValue& doc, const Blob& bin, size_t accessorIndex,
                          std::vector<float>& floatsOut, std::vector<uint32_t>& intsOut,
                          int& componentsOut)
        {
            const JValue* accessors = doc.Find("accessors");
            const JValue* bufferViews = doc.Find("bufferViews");
            if (!accessors || !bufferViews)
                return false;
            const JValue* acc = accessors->At(accessorIndex);
            if (!acc)
                return false;

            const JValue* bvIdx = acc->Find("bufferView");
            const JValue* count = acc->Find("count");
            const JValue* compType = acc->Find("componentType");
            const JValue* type = acc->Find("type");
            if (!bvIdx || !count || !compType || !type)
                return false;

            const JValue* bv = bufferViews->At((size_t)bvIdx->num);
            if (!bv)
                return false;

            const size_t bvOffset = bv->Find("byteOffset") ? (size_t)bv->Find("byteOffset")->num : 0;
            const size_t accOffset = acc->Find("byteOffset") ? (size_t)acc->Find("byteOffset")->num : 0;
            const size_t n = (size_t)count->num;

            int comps = 1;
            if (type->str == "VEC3") comps = 3;
            else if (type->str == "VEC2") comps = 2;
            else if (type->str == "VEC4") comps = 4;
            componentsOut = comps;

            const int ct = (int)compType->num;
            const size_t compSize = (ct == 5121) ? 1 : (ct == 5123) ? 2 : (ct == 5125 || ct == 5126) ? 4 : 0;
            if (compSize == 0)
                return false;

            const size_t elemSize = compSize * (size_t)comps;
            const size_t stride = bv->Find("byteStride") ? (size_t)bv->Find("byteStride")->num : elemSize;
            const size_t base = bvOffset + accOffset;
            if (base + stride * (n - 1) + elemSize > bin.size)
                return false;

            if (ct == 5126) // float
            {
                floatsOut.reserve(floatsOut.size() + n * (size_t)comps);
                for (size_t i = 0; i < n; ++i)
                    for (int c = 0; c < comps; ++c)
                    {
                        float v;
                        std::memcpy(&v, bin.data + base + i * stride + (size_t)c * 4, 4);
                        floatsOut.push_back(v);
                    }
            }
            else // integer indices
            {
                intsOut.reserve(intsOut.size() + n);
                for (size_t i = 0; i < n; ++i)
                {
                    const uint8_t* src = bin.data + base + i * stride;
                    uint32_t v = 0;
                    if (ct == 5121) v = *src;
                    else if (ct == 5123) { uint16_t t; std::memcpy(&t, src, 2); v = t; }
                    else std::memcpy(&v, src, 4);
                    intsOut.push_back(v);
                }
            }
            return true;
        }

        void AppendPrimitive(const JValue& doc, const Blob& bin, const JValue& primitive,
                             const Mat4& world, const std::string& name, Model& out)
        {
            const JValue* attrs = primitive.Find("attributes");
            if (!attrs)
                return;
            const JValue* posAcc = attrs->Find("POSITION");
            if (!posAcc)
                return;

            std::vector<float> positions;
            std::vector<uint32_t> unused;
            int comps = 0;
            if (!AccessorData(doc, bin, (size_t)posAcc->num, positions, unused, comps) || comps != 3)
                return;

            std::vector<uint32_t> indices;
            if (const JValue* idxAcc = primitive.Find("indices"))
            {
                std::vector<float> unusedF;
                int icomps = 0;
                if (!AccessorData(doc, bin, (size_t)idxAcc->num, unusedF, indices, icomps))
                    return;
            }
            else
            {
                const size_t vcount = positions.size() / 3;
                indices.resize(vcount);
                for (size_t i = 0; i < vcount; ++i)
                    indices[i] = (uint32_t)i;
            }

            const uint32_t base = (uint32_t)(out.positions.size() / 3);
            const size_t firstVertex = out.positions.size() / 3;
            const Mat4& m = world;
            for (size_t i = 0; i + 2 < positions.size(); i += 3)
            {
                const float x = positions[i], y = positions[i + 1], z = positions[i + 2];
                out.positions.push_back(m.m[0] * x + m.m[4] * y + m.m[8] * z + m.m[12]);
                out.positions.push_back(m.m[1] * x + m.m[5] * y + m.m[9] * z + m.m[13]);
                out.positions.push_back(m.m[2] * x + m.m[6] * y + m.m[10] * z + m.m[14]);
            }
            for (uint32_t idx : indices)
                out.indices.push_back(base + idx);

            Part part;
            part.name = name;
            part.firstVertex = firstVertex;
            part.vertexCount = out.positions.size() / 3 - firstVertex;
            out.parts.push_back(std::move(part));
        }

        void WalkNode(const JValue& doc, const Blob& bin, int index, const Mat4& parent, Model& out)
        {
            const JValue* nodes = doc.Find("nodes");
            const JValue* node = nodes ? nodes->At((size_t)index) : nullptr;
            if (!node)
                return;
            const Mat4 world = Mul(parent, NodeTransform(*node));

            if (const JValue* meshIdx = node->Find("mesh"))
            {
                const JValue* meshes = doc.Find("meshes");
                const JValue* mesh = meshes ? meshes->At((size_t)meshIdx->num) : nullptr;
                std::string name;
                if (const JValue* nodeName = node->Find("name"))
                    name = nodeName->str;
                else if (mesh)
                    if (const JValue* meshName = mesh->Find("name"))
                        name = meshName->str;
                if (mesh)
                    if (const JValue* prims = mesh->Find("primitives"))
                        for (const JValue& prim : prims->arr)
                            AppendPrimitive(doc, bin, prim, world, name, out);
            }

            if (const JValue* children = node->Find("children"))
                for (const JValue& child : children->arr)
                    WalkNode(doc, bin, (int)child.num, world, out);
        }
    }

    bool LoadFromFile(const std::string& path, Model& out)
    {
        out.Clear();

        FILE* f = std::fopen(path.c_str(), "rb");
        if (!f)
            return false;
        std::fseek(f, 0, SEEK_END);
        const long size = std::ftell(f);
        std::fseek(f, 0, SEEK_SET);
        if (size <= 20)
        {
            std::fclose(f);
            return false;
        }
        std::vector<uint8_t> bytes((size_t)size);
        const size_t read = std::fread(bytes.data(), 1, bytes.size(), f);
        std::fclose(f);
        if (read != bytes.size())
            return false;

        const Blob file{ bytes.data(), bytes.size() };
        uint32_t magic = 0, version = 0, length = 0;
        ReadU32(file, 0, magic);
        ReadU32(file, 4, version);
        ReadU32(file, 8, length);
        if (magic != 0x46546C67u || version != 2) // "glTF"
            return false;

        uint32_t jsonLen = 0, jsonType = 0;
        ReadU32(file, 12, jsonLen);
        ReadU32(file, 16, jsonType);
        if (jsonType != 0x4E4F534Au || 20u + jsonLen > bytes.size()) // "JSON"
            return false;

        const size_t binOff = 20 + ((jsonLen + 3u) & ~3u);
        Blob bin{};
        if (binOff + 8 <= bytes.size())
        {
            uint32_t binLen = 0, binType = 0;
            ReadU32(file, binOff, binLen);
            ReadU32(file, binOff + 4, binType);
            if (binType == 0x004E4942u) // "BIN"
                bin = Blob{ bytes.data() + binOff + 8,
                            (size_t)binLen < bytes.size() - binOff - 8 ? (size_t)binLen
                                                                      : bytes.size() - binOff - 8 };
        }

        JsonParser parser{ (const char*)bytes.data() + 20, (const char*)bytes.data() + 20 + jsonLen };
        const JValue doc = parser.ParseValue();
        if (!parser.ok)
            return false;

        const JValue* scenes = doc.Find("scenes");
        const JValue* sceneIdx = doc.Find("scene");
        const JValue* scene = nullptr;
        if (scenes)
        {
            if (sceneIdx)
                scene = scenes->At((size_t)sceneIdx->num);
            else if (scenes->Count() > 0)
                scene = scenes->At(0);
        }
        if (!scene)
            return false;

        const Mat4 identity = Mat4::Identity();
        if (const JValue* roots = scene->Find("nodes"))
            for (const JValue& root : roots->arr)
                WalkNode(doc, bin, (int)root.num, identity, out);

        return !out.indices.empty();
    }
}
