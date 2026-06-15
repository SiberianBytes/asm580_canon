// link580 — linker for .obj files (OBJ_FORMAT.md / Dima asm580_canon)
// Usage: link580 out.bin mod1.obj [mod2.obj ...] [--hex out.hex] [--map out.map] [--sym out.sym]
// .obj v1: sections at load 0, same-name sections append.
// .obj v2: per-section loadAddr (ORG / section map); multi-module same-name still appends.

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <algorithm>

using namespace std;

static uint16_t readLe16(istream& in) {
    uint8_t b[2];
    in.read(reinterpret_cast<char*>(b), 2);
    return (uint16_t)b[0] | ((uint16_t)b[1] << 8);
}

static string readName(istream& in) {
    uint8_t len = 0;
    in.read(reinterpret_cast<char*>(&len), 1);
    string s(len, '\0');
    if (len > 0) in.read(&s[0], len);
    return s;
}

struct ObjSection {
    string name;
    uint16_t loadAddr;
    vector<uint8_t> data;
};

struct ObjSymbol {
    string name;
    uint16_t sectionIdx;
    uint16_t offset;
    uint8_t flags;
};

struct ObjReloc {
    uint16_t sectionIdx;
    uint16_t offset;
    uint8_t length;
    string symbol;
};

struct ObjFile {
    vector<ObjSection> sections;
    vector<ObjSymbol> symbols;
    vector<ObjReloc> relocs;
};

struct GlobalSection {
    string name;
    uint32_t loadAddr;
    uint32_t size;
};

struct PendingReloc {
    uint32_t patchAt;
    uint8_t length;
    string symbol;
};

static bool loadObj(const string& path, ObjFile& obj, int& outVersion) {
    ifstream in(path, ios::binary);
    if (!in) {
        cerr << "Error: cannot open " << path << endl;
        return false;
    }
    uint8_t magic[2];
    in.read(reinterpret_cast<char*>(magic), 2);
    if (magic[0] != 0x80 || magic[1] != 0x00) {
        cerr << "Error: invalid .obj magic in " << path << endl;
        return false;
    }
    uint8_t ver = 0;
    in.read(reinterpret_cast<char*>(&ver), 1);
    if (ver != 1 && ver != 2) {
        cerr << "Error: unsupported .obj version " << (int)ver << " in " << path << endl;
        return false;
    }
    outVersion = ver;
    uint16_t nSec = readLe16(in);
    obj.sections.clear();
    for (uint16_t i = 0; i < nSec; ++i) {
        ObjSection sec;
        sec.name = readName(in);
        sec.loadAddr = (ver >= 2) ? readLe16(in) : 0;
        uint16_t sz = readLe16(in);
        sec.data.resize(sz);
        if (sz > 0) in.read(reinterpret_cast<char*>(sec.data.data()), sz);
        obj.sections.push_back(sec);
    }
    uint16_t nSym = readLe16(in);
    obj.symbols.clear();
    for (uint16_t i = 0; i < nSym; ++i) {
        ObjSymbol sym;
        sym.name = readName(in);
        sym.sectionIdx = readLe16(in);
        sym.offset = readLe16(in);
        sym.flags = 0;
        in.read(reinterpret_cast<char*>(&sym.flags), 1);
        obj.symbols.push_back(sym);
    }
    uint16_t nRel = readLe16(in);
    obj.relocs.clear();
    for (uint16_t i = 0; i < nRel; ++i) {
        ObjReloc r;
        r.sectionIdx = readLe16(in);
        r.offset = readLe16(in);
        r.length = 0;
        in.read(reinterpret_cast<char*>(&r.length), 1);
        r.symbol = readName(in);
        obj.relocs.push_back(r);
    }
    return true;
}

static void ensureImageSize(vector<uint8_t>& image, uint32_t need) {
    if (image.size() < need)
        image.resize(need, 0);
}

static bool writeIntelHex(const string& path, const vector<uint8_t>& image, uint32_t org = 0) {
    ofstream out(path);
    if (!out) {
        cerr << "Error: cannot create " << path << endl;
        return false;
    }
    const int recSize = 16;
    for (size_t i = 0; i < image.size(); i += recSize) {
        int len = (int)min((size_t)recSize, image.size() - i);
        uint32_t addr = org + (uint32_t)i;
        int sum = len + (int)((addr >> 8) & 0xFF) + (int)(addr & 0xFF);
        out << ':' << hex << uppercase << setw(2) << setfill('0') << len
            << setw(4) << setfill('0') << addr << "00";
        for (int j = 0; j < len; ++j) {
            uint8_t b = image[i + j];
            out << setw(2) << setfill('0') << (int)b;
            sum += b;
        }
        out << setw(2) << setfill('0') << (((-sum) & 0xFF)) << dec << endl;
    }
    out << ":00000001FF" << endl;
    cout << "Intel HEX written to " << path << endl;
    return true;
}

static bool writeSectionMap(const string& path, const vector<GlobalSection>& globals) {
    ofstream out(path);
    if (!out) {
        cerr << "Error: cannot create " << path << endl;
        return false;
    }
    for (const GlobalSection& g : globals) {
        out << g.name << ' '
            << hex << uppercase << setw(4) << setfill('0') << g.loadAddr << ' '
            << setw(4) << setfill('0') << g.size << dec << endl;
    }
    cout << "Section map written to " << path << endl;
    return true;
}

static bool writeSymbolFile(const string& path, const map<string, uint32_t>& globalSym) {
    ofstream out(path);
    if (!out) {
        cerr << "Error: cannot create " << path << endl;
        return false;
    }
    vector<pair<uint32_t, string>> rows;
    rows.reserve(globalSym.size());
    for (const auto& p : globalSym)
        rows.push_back({p.second, p.first});
    sort(rows.begin(), rows.end());
    for (const auto& p : rows) {
        out << hex << uppercase << setw(4) << setfill('0') << p.first
            << ' ' << p.second << dec << endl;
    }
    cout << "Symbol file written to " << path << endl;
    return true;
}

int main(int argc, char* argv[]) {
    if (argc < 3) {
        cerr << "Usage: link580 output.bin module1.obj [module2.obj ...] [--hex file.hex] [--map file.map] [--sym file.sym]" << endl;
        return 1;
    }

    string outPath = argv[1];
    string hexPath;
    string mapPath;
    string symPath;
    vector<string> objPaths;
    for (int ai = 2; ai < argc; ++ai) {
        string arg = argv[ai];
        if (arg == "--hex" && ai + 1 < argc) {
            hexPath = argv[++ai];
        } else if (arg == "--map" && ai + 1 < argc) {
            mapPath = argv[++ai];
        } else if (arg == "--sym" && ai + 1 < argc) {
            symPath = argv[++ai];
        } else {
            objPaths.push_back(arg);
        }
    }
    if (objPaths.empty()) {
        cerr << "Error: no input .obj files" << endl;
        return 1;
    }

    vector<uint8_t> image;
    vector<GlobalSection> globals;
    map<string, size_t> nameToIdx;
    map<string, uint32_t> globalSym;
    vector<PendingReloc> pending;

    for (const string& path : objPaths) {
        ObjFile obj;
        int ver = 1;
        if (!loadObj(path, obj, ver)) return 1;

        vector<uint32_t> chunkBase(obj.sections.size(), 0);

        for (size_t si = 0; si < obj.sections.size(); ++si) {
            const ObjSection& sec = obj.sections[si];
            uint32_t placeAt;
            size_t gIdx;

            if (nameToIdx.count(sec.name)) {
                gIdx = nameToIdx[sec.name];
                GlobalSection& g = globals[gIdx];
                placeAt = g.loadAddr + g.size;
                ensureImageSize(image, placeAt + (uint32_t)sec.data.size());
                if (!sec.data.empty())
                    memcpy(image.data() + placeAt, sec.data.data(), sec.data.size());
                g.size += (uint32_t)sec.data.size();
            } else {
                gIdx = globals.size();
                nameToIdx[sec.name] = gIdx;
                placeAt = sec.loadAddr;
                globals.push_back({sec.name, placeAt, (uint32_t)sec.data.size()});
                ensureImageSize(image, placeAt + (uint32_t)sec.data.size());
                if (!sec.data.empty())
                    memcpy(image.data() + placeAt, sec.data.data(), sec.data.size());
            }
            chunkBase[si] = placeAt;
        }

        for (const ObjSymbol& sym : obj.symbols) {
            if (sym.flags != 1 || sym.sectionIdx == 0xFFFF) continue;
            if (sym.sectionIdx >= obj.sections.size()) continue;
            uint32_t addr = chunkBase[sym.sectionIdx] + sym.offset;
            if (globalSym.count(sym.name)) {
                cerr << "Error: duplicate PUBLIC '" << sym.name << "'" << endl;
                return 1;
            }
            globalSym[sym.name] = addr;
        }

        for (const ObjReloc& r : obj.relocs) {
            if (r.sectionIdx >= obj.sections.size()) continue;
            uint32_t patchAt = chunkBase[r.sectionIdx] + r.offset;
            pending.push_back({patchAt, r.length, r.symbol});
        }
    }

    for (const PendingReloc& r : pending) {
        auto it = globalSym.find(r.symbol);
        if (it == globalSym.end()) {
            cerr << "Error: unresolved EXTRN '" << r.symbol << "'" << endl;
            return 1;
        }
        if (r.patchAt + r.length > image.size()) {
            cerr << "Error: reloc out of range for '" << r.symbol << "'" << endl;
            return 1;
        }
        uint32_t val = it->second;
        if (r.length == 2) {
            image[r.patchAt] = (uint8_t)(val & 0xFF);
            image[r.patchAt + 1] = (uint8_t)((val >> 8) & 0xFF);
        } else if (r.length == 1) {
            image[r.patchAt] = (uint8_t)(val & 0xFF);
        }
    }

    ofstream out(outPath, ios::binary);
    if (!out) {
        cerr << "Error: cannot create " << outPath << endl;
        return 1;
    }
    out.write(reinterpret_cast<const char*>(image.data()), image.size());
    cout << "Linked " << image.size() << " bytes -> " << outPath << endl;

    if (!hexPath.empty()) {
        if (!writeIntelHex(hexPath, image, 0)) return 1;
    }
    if (!mapPath.empty()) {
        if (!writeSectionMap(mapPath, globals)) return 1;
    }
    if (!symPath.empty()) {
        if (!writeSymbolFile(symPath, globalSym)) return 1;
    }
    return 0;
}
