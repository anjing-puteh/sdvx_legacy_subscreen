// Konami .ifs reader: just enough for jacket archives.
//
// File: big-endian header {u32 0x6CAD8F89, u16 version, u16 ~version, u32 time,
// u32 tree size, u32 data start, [16-byte md5 if version > 1]}, then a KBin (binary XML)
// manifest up to "data start". In the manifest a file is a 3s32 node {offset, size, time}
// (offset relative to data start); folders are void nodes. Names are escaped: "_E" = '.'.
// tex/texturelist.xml (itself KBin) gives each texture's format and, per image, imgrect /
// uvrect in half-pixels. The texture file is avslz-compressed ({u32 BE size, u32 BE
// compressed size} + LZ77) raw pixels covering imgrect; argb8888rev = B, G, R, A bytes.
#include "ifs.h"
#include <cstring>
#include <map>
#include <memory>

namespace ifs {

namespace {

uint32_t be32(const uint8_t* p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
uint16_t be16(const uint8_t* p) { return (uint16_t)(p[0] << 8 | p[1]); }

struct Node {
    std::string name;
    int type = 0;
    std::map<std::string, std::string> attrs;
    std::vector<int64_t> nums;          // numeric values, all elements
    std::vector<uint8_t> bin;           // bin / str
    std::vector<std::unique_ptr<Node>> kids;
    const Node* child(const char* n) const {
        for (auto& k : kids)
            if (k->name == n) return k.get();
        return nullptr;
    }
};

// element size and count for the numeric types we may meet; 0 = not numeric
void type_info(int t, int& size, int& count, bool& is_signed, bool& is_float) {
    size = 0; count = 1; is_signed = false; is_float = false;
    static const int base_size[] = {1, 1, 2, 2, 4, 4, 8, 8};  // s8 u8 s16 u16 s32 u32 s64 u64
    if (t >= 2 && t <= 9) { size = base_size[t - 2]; is_signed = (t % 2) == 0; return; }
    if (t == 12) { size = 1; count = 4; return; }               // ip4
    if (t == 13) { size = 4; return; }                          // time
    if (t == 14) { size = 4; is_float = true; return; }
    if (t == 15) { size = 8; is_float = true; return; }
    if (t >= 16 && t <= 45) {                                   // 2.., 3.., 4.. vectors
        int group = (t - 16) / 10, k = (t - 16) % 10;
        count = group + 2;
        if (k < 8) { size = base_size[k]; is_signed = (k % 2) == 0; }
        else { size = k == 8 ? 4 : 8; is_float = true; }
        return;
    }
    if (t >= 52 && t <= 55) { size = 1; count = t - 51; return; }  // bool vectors
}

class KBin {
public:
    bool parse(const uint8_t* b, size_t n, Node& root, std::string& err) {
        if (n < 8 || b[0] != 0xA0) { err = "kbin signature"; return false; }
        compressed_ = b[1] == 0x42;
        uint32_t nlen = be32(b + 4);
        if (8 + (size_t)nlen + 4 > n) { err = "kbin node size"; return false; }
        nodes_ = b + 8;
        nend_ = nlen;
        uint32_t dlen = be32(b + 8 + nlen);
        if (8 + (size_t)nlen + 4 + dlen > n) { err = "kbin data size"; return false; }
        data_ = b + 8 + nlen + 4;
        dsize_ = dlen;
        std::vector<Node*> stack{&root};
        while (np_ < nend_) {
            int t = nodes_[np_++];
            bool array = (t & 0x40) != 0;
            t &= 0xBF;
            if (t == 0) continue;
            if (t == 0xBE) {
                if (stack.size() > 1) stack.pop_back();
                continue;
            }
            if (t == 0xBF) break;
            std::string nm;
            if (!name(nm)) { err = "kbin name"; return false; }
            if (t == 46) {  // attribute
                std::vector<uint8_t> v;
                if (!sized(v)) { err = "kbin attr"; return false; }
                std::string s(v.begin(), v.end());
                while (!s.empty() && s.back() == 0) s.pop_back();
                stack.back()->attrs[nm] = s;
                continue;
            }
            auto node = std::make_unique<Node>();
            node->name = nm;
            node->type = t;
            Node* raw = node.get();
            stack.back()->kids.push_back(std::move(node));
            stack.push_back(raw);
            if (t == 1) continue;
            if (t == 10 || t == 11) {
                if (!sized(raw->bin)) { err = "kbin bin"; return false; }
                continue;
            }
            int size, count;
            bool sgn, flt;
            type_info(t, size, count, sgn, flt);
            if (!size) { err = "kbin type " + std::to_string(t); return false; }
            std::vector<uint8_t> v;
            if (array) {
                if (!sized(v)) { err = "kbin array"; return false; }
            } else if (!fixed(size * count, v)) {
                err = "kbin value";
                return false;
            }
            for (size_t i = 0; i + size <= v.size(); i += size) {
                int64_t x = 0;
                if (flt) { x = 0; }
                else if (size == 1) x = sgn ? (int8_t)v[i] : v[i];
                else if (size == 2) x = sgn ? (int16_t)be16(&v[i]) : be16(&v[i]);
                else if (size == 4) x = sgn ? (int32_t)be32(&v[i]) : be32(&v[i]);
                else x = (int64_t)((uint64_t)be32(&v[i]) << 32 | be32(&v[i + 4]));
                raw->nums.push_back(x);
            }
        }
        return true;
    }

private:
    const uint8_t* nodes_ = nullptr;
    size_t nend_ = 0, np_ = 0;
    const uint8_t* data_ = nullptr;
    size_t dsize_ = 0, dp_ = 0, bytep_ = 0, wordp_ = 0;
    bool compressed_ = true;

    bool name(std::string& s) {
        static const char kSix[] = "0123456789:ABCDEFGHIJKLMNOPQRSTUVWXYZ_abcdefghijklmnopqrstuvwxyz";
        if (np_ >= nend_) return false;
        if (compressed_) {
            int len = nodes_[np_++];
            size_t nbytes = ((size_t)len * 6 + 7) / 8;
            if (np_ + nbytes > nend_) return false;
            for (int i = 0; i < len; i++) {
                size_t bit = (size_t)i * 6;
                int v = 0;
                for (int k = 0; k < 6; k++) {
                    size_t b = bit + k;
                    v = (v << 1) | ((nodes_[np_ + b / 8] >> (7 - b % 8)) & 1);
                }
                s.push_back(kSix[v]);
            }
            np_ += nbytes;
        } else {
            int len = (nodes_[np_++] & 0xBF) + 1;
            if (np_ + len > nend_) return false;
            s.assign((const char*)nodes_ + np_, len);
            np_ += len;
        }
        return true;
    }
    void align() { dp_ = (dp_ + 3) & ~(size_t)3; }
    bool sized(std::vector<uint8_t>& v) {
        if (dp_ + 4 > dsize_) return false;
        uint32_t len = be32(data_ + dp_);
        dp_ += 4;
        if (dp_ + len > dsize_) return false;
        v.assign(data_ + dp_, data_ + dp_ + len);
        dp_ += len;
        align();
        return true;
    }
    bool fixed(int size, std::vector<uint8_t>& v) {
        const uint8_t* p;
        if (size == 1) {
            if (bytep_ % 4 == 0) { bytep_ = dp_; dp_ += 4; }
            if (bytep_ + 1 > dsize_) return false;
            p = data_ + bytep_;
            bytep_ += 1;
        } else if (size == 2) {
            if (wordp_ % 4 == 0) { wordp_ = dp_; dp_ += 4; }
            if (wordp_ + 2 > dsize_) return false;
            p = data_ + wordp_;
            wordp_ += 2;
        } else {
            if (dp_ + size > dsize_) return false;
            p = data_ + dp_;
            dp_ += size;
            align();
        }
        v.assign(p, p + size);
        return true;
    }
};

const Node* find_tex(const Node& root) {
    for (auto& k : root.kids) {
        if (k->name == "tex" && !k->kids.empty()) return k.get();  // folders carry a timestamp
        if (const Node* t = find_tex(*k)) return t;
    }
    return nullptr;
}

}  // namespace

std::vector<uint8_t> lz_decompress(const uint8_t* src, size_t n, size_t expect) {
    std::vector<uint8_t> out;
    out.reserve(expect);
    size_t i = 0;
    while (i < n && out.size() < expect) {
        uint8_t flag = src[i++];
        for (int bit = 0; bit < 8 && out.size() < expect; bit++, flag >>= 1) {
            if (flag & 1) {
                if (i >= n) return out;
                out.push_back(src[i++]);
            } else {
                if (i + 1 >= n) return out;
                unsigned w = (unsigned)src[i] << 8 | src[i + 1];
                i += 2;
                if (w == 0) return out;
                size_t pos = w >> 4, len = (w & 0xF) + 3;
                for (size_t k = 0; k < len; k++) out.push_back(pos <= out.size() ? out[out.size() - pos] : 0);
            }
        }
    }
    return out;
}

bool load_image(const std::vector<uint8_t>& f, std::vector<uint32_t>& pixels, int& w, int& h, std::string* error) {
    std::string err;
    auto fail = [&](const std::string& e) {
        if (error) *error = e;
        return false;
    };
    if (f.size() < 0x24 || be32(&f[0]) != 0x6CAD8F89) return fail("not an ifs file");
    uint16_t ver = be16(&f[4]);
    uint32_t data_start = be32(&f[0x10]);
    size_t hdr = ver > 1 ? 0x24 : 0x14;
    if (data_start > f.size() || data_start <= hdr) return fail("bad ifs header");
    Node root;
    KBin manifest;
    if (!manifest.parse(&f[hdr], data_start - hdr, root, err)) return fail("manifest: " + err);
    const Node* tex = find_tex(root);
    if (!tex) return fail("no tex folder");
    auto file_data = [&](const Node* n, const uint8_t*& p, size_t& len) {
        if (!n || n->nums.size() < 2) return false;
        size_t off = data_start + (size_t)n->nums[0];
        len = (size_t)n->nums[1];
        if (off + len > f.size()) return false;
        p = &f[off];
        return true;
    };
    const Node* list = nullptr;
    const Node* texfile = nullptr;
    for (auto& k : tex->kids) {
        if (k->name.compare(0, 11, "texturelist") == 0) list = k.get();
        else if (k->type == 30 && !texfile) texfile = k.get();  // 3s32 = a file
    }
    const uint8_t* lp;
    size_t ll;
    if (!file_data(list, lp, ll)) return fail("no texturelist");
    Node tl;
    KBin listk;
    if (!listk.parse(lp, ll, tl, err)) return fail("texturelist: " + err);
    const Node* tlist = tl.child("texturelist");
    const Node* texture = tlist ? tlist->child("texture") : nullptr;
    const Node* image = texture ? texture->child("image") : nullptr;
    const Node* imgrect = image ? image->child("imgrect") : nullptr;
    const Node* uvrect = image ? image->child("uvrect") : nullptr;
    if (!imgrect || imgrect->nums.size() < 4) return fail("no image in texturelist");
    auto fmt = texture->attrs.find("format");
    if (fmt == texture->attrs.end() || fmt->second != "argb8888rev")
        return fail("texture format " + (fmt == texture->attrs.end() ? std::string("?") : fmt->second));
    int iw = (int)(imgrect->nums[1] - imgrect->nums[0]) / 2, ih = (int)(imgrect->nums[3] - imgrect->nums[2]) / 2;
    if (iw <= 0 || ih <= 0 || iw > 4096 || ih > 4096) return fail("bad image size");
    const uint8_t* tp;
    size_t tlen;
    if (!file_data(texfile, tp, tlen)) return fail("no texture data");
    size_t want = (size_t)iw * ih * 4;
    std::vector<uint8_t> raw;
    auto comp = tlist->attrs.find("compress");
    if (comp != tlist->attrs.end() && comp->second == "avslz") {
        if (tlen < 8) return fail("short texture");
        size_t usize = be32(tp), csize = be32(tp + 4);
        if (usize != want) return fail("texture size " + std::to_string(usize) + " != " + std::to_string(want));
        raw = lz_decompress(tp + 8, std::min(csize, tlen - 8), usize);
    } else {
        raw.assign(tp, tp + tlen);
    }
    if (raw.size() < want) return fail("texture data short");
    // crop to uvrect (relative to imgrect), half-pixels
    int x0 = 0, y0 = 0, x1 = iw, y1 = ih;
    if (uvrect && uvrect->nums.size() >= 4) {
        x0 = (int)(uvrect->nums[0] - imgrect->nums[0]) / 2;
        x1 = (int)(uvrect->nums[1] - imgrect->nums[0]) / 2;
        y0 = (int)(uvrect->nums[2] - imgrect->nums[2]) / 2;
        y1 = (int)(uvrect->nums[3] - imgrect->nums[2]) / 2;
        if (x0 < 0 || y0 < 0 || x1 > iw || y1 > ih || x1 <= x0 || y1 <= y0) { x0 = y0 = 0; x1 = iw; y1 = ih; }
    }
    w = x1 - x0;
    h = y1 - y0;
    pixels.resize((size_t)w * h);
    for (int y = 0; y < h; y++) {
        const uint8_t* row = &raw[((size_t)(y + y0) * iw + x0) * 4];
        for (int x = 0; x < w; x++) {
            const uint8_t* p = row + x * 4;  // B G R A
            pixels[(size_t)y * w + x] = (uint32_t)p[3] << 24 | (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0];
        }
    }
    return true;
}

}  // namespace ifs
