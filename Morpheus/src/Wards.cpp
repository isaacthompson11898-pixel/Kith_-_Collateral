// Wards (STREAMING.md): the grid, the residents who live in it, the crowd that fills it, and promotion.
//
// Determinism: everything here uses its own random streams (seeded from the world seed and the ward or
// crowd slot), never the world's main Rng. Adding wards changes nothing else the world does, and the
// same crowd slot always gives the same person, whatever happened before.
#include "Systems.h"
#include "morpheus/Wards.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <set>
#include <tuple>

namespace morpheus {

namespace {

// shortcut: content data in code; moves to DT_WardTypes when the UE layer lands.
// Job weights per ward type, in Occupation order:
// Labourer, Grower, WaterTech, Medic, Mechanic, Chemist, Merchant, Fence, Clerk, Hunter, Enforcer.
// No Enforcers below the Docks (GDD World), so Foundation and Undertrack types carry none.
enum Lean { kNoLean, kAshgate, kUnion, kMeridian, kQuietHand };
struct TypeInfo {
    const char* name;
    int jobs[int(Occupation::Count)];
    Lean lean;
    const char* scan;  // what a crowd member of this type scans as
};
const TypeInfo kTypes[] = {
    // Foundation
    {"fight pits", {3, 0, 0, 1, 0, 0, 1, 2, 0, 1, 0}, kAshgate, "pit hand"},
    {"chem labs", {2, 0, 0, 0, 0, 4, 0, 1, 0, 0, 0}, kAshgate, "lab worker"},
    {"housing stack", {3, 2, 0, 1, 1, 0, 1, 0, 1, 0, 0}, kNoLean, "resident"},
    {"water treatment", {2, 0, 4, 0, 1, 0, 0, 0, 0, 0, 0}, kNoLean, "water worker"},
    {"scrap market", {1, 0, 0, 0, 2, 0, 3, 2, 0, 0, 0}, kQuietHand, "trader"},
    {"mine works", {4, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0}, kNoLean, "miner"},
    {"shrine", {1, 1, 0, 2, 0, 0, 0, 0, 1, 0, 0}, kNoLean, "pilgrim"},
    // The Undertrack
    {"transit platform", {2, 0, 0, 0, 1, 0, 2, 0, 2, 0, 0}, kNoLean, "commuter"},
    {"tunnel camp", {3, 1, 0, 0, 0, 0, 0, 2, 0, 0, 0}, kAshgate, "squatter"},
    {"sewer works", {3, 0, 3, 0, 1, 0, 0, 0, 0, 0, 0}, kNoLean, "sewer worker"},
    {"bunker", {1, 0, 0, 0, 2, 0, 0, 0, 0, 1, 0}, kNoLean, "bunker hand"},
    {"black market", {0, 0, 0, 0, 0, 1, 2, 4, 0, 0, 0}, kQuietHand, "dealer"},
    // Freightline Docks
    {"depot", {3, 0, 0, 0, 0, 0, 2, 0, 1, 0, 0}, kUnion, "dock hand"},
    {"crane yard", {3, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0}, kUnion, "crane hand"},
    {"customs gate", {0, 0, 0, 0, 0, 0, 1, 0, 3, 0, 2}, kUnion, "customs clerk"},
    {"warehouse row", {3, 0, 0, 0, 0, 0, 2, 1, 0, 0, 0}, kUnion, "warehouse hand"},
    {"mechanic bay", {1, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0}, kUnion, "mechanic"},
    {"dam works", {1, 0, 3, 0, 2, 0, 0, 0, 0, 0, 0}, kNoLean, "dam worker"},
    {"waterfront", {2, 2, 0, 0, 0, 0, 2, 0, 0, 0, 1}, kNoLean, "dock local"},
    // Halo Row
    {"bazaar", {0, 1, 0, 0, 0, 0, 4, 1, 0, 0, 1}, kNoLean, "stallholder"},
    {"canal market", {0, 2, 0, 0, 0, 0, 3, 0, 0, 0, 1}, kNoLean, "canal trader"},
    {"nightlife strip", {0, 0, 0, 0, 0, 0, 2, 2, 1, 0, 1}, kQuietHand, "night worker"},
    {"clinic", {0, 0, 0, 4, 0, 0, 0, 0, 1, 0, 0}, kNoLean, "clinic worker"},
    // Glasswater Exchange
    {"office towers", {0, 0, 0, 0, 0, 0, 1, 0, 4, 0, 1}, kMeridian, "office worker"},
    {"vaults", {0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 3}, kMeridian, "vault guard"},
    {"data centre", {0, 0, 0, 0, 2, 0, 0, 0, 3, 0, 1}, kMeridian, "data tech"},
    {"plaza", {0, 0, 0, 0, 0, 0, 2, 0, 2, 0, 1}, kNoLean, "passer-by"},
};

const TypeInfo* TypeOf(const std::string& name) {
    for (const TypeInfo& t : kTypes)
        if (name == t.name) return &t;
    return nullptr;
}

const char* LevelCode(District d) {
    static const char* n[] = {"FND", "UND", "DOC", "HAL", "GLW"};
    return n[int(d)];
}
const char* SegmentCode(Segment s) {
    static const char* n[] = {"", "N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    return n[int(s)];
}
const char* BandCode(Band b) {
    static const char* n[] = {"LOW", "MID", "UP"};
    return n[int(b)];
}

std::string Upper(const std::string& s) {
    std::string o;
    for (char c : s) o += c == ' ' ? '_' : char(std::toupper(static_cast<unsigned char>(c)));
    return o;
}
std::string Title(const std::string& s) {
    std::string o = s;
    bool start = true;
    for (char& c : o) {
        if (start && std::isalpha(static_cast<unsigned char>(c))) c = char(std::toupper(static_cast<unsigned char>(c)));
        start = c == ' ' || c == '-';
    }
    return o;
}

/** Compass segment of an offset from the centre, without atan2 (exact on every compiler). */
Segment SegmentOf(double dx, double dy) {
    const double t = 0.41421356237309503;  // tan(22.5 degrees)
    const double ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    if (ax <= ay * t) return dy >= 0 ? Segment::N : Segment::S;
    if (ay <= ax * t) return dx >= 0 ? Segment::E : Segment::W;
    if (dx >= 0) return dy >= 0 ? Segment::NE : Segment::SE;
    return dy >= 0 ? Segment::NW : Segment::SW;
}

/** Ring index by squared distance (no sqrt). */
int RingOf(double dx, double dy, double width) {
    const double d2 = dx * dx + dy * dy;
    int r = 0;
    while (d2 >= (r + 1) * width * (r + 1) * width) ++r;
    return r;
}

uint64_t Mix(uint64_t x) {
    x ^= x >> 33;
    x *= 0xff51afd7ed558ccdULL;
    x ^= x >> 33;
    x *= 0xc4ceb9fe1a85ec53ULL;
    x ^= x >> 33;
    return x;
}

template <typename T>
double Median(std::vector<T> v) {
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    const size_t n = v.size();
    return n % 2 ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}

int SegIndex(Segment s) { return int(s) - 1; }  // N = 0 .. NW = 7
bool SegAdjacent(Segment a, Segment b) {
    if (a == Segment::None || b == Segment::None) return false;
    const int d = (SegIndex(a) - SegIndex(b) + 8) % 8;
    return d == 1 || d == 7;
}

} // namespace

const std::vector<std::string>& WardTypes(District level) {
    static const std::vector<std::string> lists[kDistricts] = {
        {"fight pits", "chem labs", "housing stack", "water treatment", "scrap market", "mine works", "shrine"},
        {"transit platform", "tunnel camp", "sewer works", "bunker", "black market"},
        {"depot", "crane yard", "customs gate", "warehouse row", "mechanic bay", "dam works", "waterfront"},
        {"bazaar", "canal market", "nightlife strip", "housing stack", "clinic"},
        {"office towers", "vaults", "data centre", "plaza"},
    };
    return lists[int(level)];
}

std::string WardName(const Ward& w) {
    if (w.outskirts) return "the " + Title(ToString(w.segment)) + " Outskirts";
    const std::string place = (w.band == Band::Mid ? std::string() : Title(ToString(w.band)) + " ") + Title(w.type);
    if (w.ring == 0) return "the Core, " + place;
    return "Ward " + std::to_string(w.ring) + " " + Title(ToString(w.segment)) + ", " + place;
}

std::string WardPhrase(const Ward& w) {
    if (w.outskirts) return std::string("the ") + ToString(w.segment) + " outskirts";
    const std::string place = std::string("the ") + (w.band == Band::Mid ? "" : std::string(ToString(w.band)) + " ") + w.type;
    if (w.ring == 0) return place + " in the Core";
    return place + " in Ward " + std::to_string(w.ring) + " " + Title(ToString(w.segment));
}

std::vector<Ward> BuildWardGrid(const Tuning& t, const std::vector<LevelBounds>& levels, const std::vector<BuildingInfo>& buildings,
                                std::vector<WardFrame>* frames) {
    std::vector<Ward> out;
    if (frames) frames->clear();
    const double width = std::max(1.0, t.ward_ring_width_m);
    for (const LevelBounds& lb : levels) {
        const double cx = 0.5 * (lb.minX + lb.maxX), cy = 0.5 * (lb.minY + lb.maxY);
        const double height = std::max(1e-6, lb.maxZ - lb.minZ);
        const auto& types = WardTypes(lb.level);
        const std::set<std::string> valid(types.begin(), types.end());

        struct Placed { int ring; Segment seg; Band band; const BuildingInfo* b; };
        std::vector<Placed> placed;
        std::map<std::pair<int, int>, int> cell;  // (ring, segment) -> buildings; the core is (0, 0)
        int maxRing = 0;
        for (const BuildingInfo& b : buildings) {
            if (b.level != lb.level) continue;
            const double dx = b.x - cx, dy = b.y - cy;
            const int ring = RingOf(dx, dy, width);
            const Segment seg = ring == 0 ? Segment::None : SegmentOf(dx, dy);
            const double rel = (b.z - lb.minZ) / height;
            const Band band = rel < 1.0 / 3.0 ? Band::Lower : rel < 2.0 / 3.0 ? Band::Mid : Band::Upper;
            placed.push_back({ring, seg, band, &b});
            ++cell[{ring, int(seg)}];
            maxRing = std::max(maxRing, ring);
        }
        if (placed.empty()) continue;

        // Outskirts by density (STREAMING.md 2.2): buildings per unit of ground, not per ring segment. An outer
        // ring segment covers far more ground than an inner one (ring 15's is 31 times ring 1's), so counting
        // buildings would call a thin edge dense. Ground is measured on a sample grid clipped to the level's
        // bounds, so a segment cut off by the map edge isn't called sparse either.
        std::map<std::pair<int, int>, double> ground;
        {
            const double spanX = lb.maxX - lb.minX, spanY = lb.maxY - lb.minY;
            const double step = std::max({width / 8.0, spanX / 600.0, spanY / 600.0, 1e-3});
            for (double y = lb.minY + step * 0.5; y < lb.maxY; y += step)
                for (double x = lb.minX + step * 0.5; x < lb.maxX; x += step) {
                    const double dx = x - cx, dy = y - cy;
                    const int r = RingOf(dx, dy, width);
                    ground[{r, r == 0 ? 0 : int(SegmentOf(dx, dy))}] += step * step;
                }
        }
        auto density = [&](int r, int s) {
            const auto c = cell.find({r, s});
            if (c == cell.end()) return 0.0;
            const auto g = ground.find({r, s});
            // A building outside the bounds (sloppy input) still counts, over a minimum of one sample of ground.
            return c->second / std::max(g == ground.end() ? 0.0 : g->second, width * width / 64.0);
        };
        std::vector<double> densities;
        for (const auto& [k, n] : cell) densities.push_back(density(k.first, k.second));
        const double cut = t.ward_outskirts_frac * Median(densities);
        // Past the last dense ring of each segment: a thin ring between two dense ones (a canal, a yard) stays city.
        int outFrom[9];
        for (int s = 1; s <= 8; ++s) {
            int lastDense = 0;
            for (int r = 1; r <= maxRing; ++r)
                if (density(r, s) >= cut && density(r, s) > 0) lastDense = r;
            outFrom[s] = lastDense + 1;
        }
        if (frames) {
            WardFrame f;
            f.level = lb.level;
            f.cx = cx;
            f.cy = cy;
            f.minZ = lb.minZ;
            f.maxZ = lb.maxZ;
            f.ringWidth = width;
            for (int s = 1; s <= 8; ++s) f.outFrom[s] = outFrom[s];
            frames->push_back(f);
        }

        // Group buildings into wards: (ring, segment, band), or (outskirts, segment).
        struct Key { bool out; int ring; int seg; int band; bool operator<(const Key& o) const {
            return std::tie(out, ring, seg, band) < std::tie(o.out, o.ring, o.seg, o.band); } };
        std::map<Key, std::map<std::string, int>> tags;
        std::map<Key, int> count;
        for (const Placed& p : placed) {
            const bool outskirts = p.ring > 0 && p.ring >= outFrom[int(p.seg)];
            const Key k = outskirts ? Key{true, 0, int(p.seg), 0} : Key{false, p.ring, int(p.seg), int(p.band)};
            ++count[k];
            if (valid.count(p.b->tag)) ++tags[k][p.b->tag];
        }
        const size_t first = out.size();
        for (const auto& [k, n] : count) {
            Ward wd;
            wd.level = lb.level;
            wd.outskirts = k.out;
            wd.segment = Segment(k.seg);
            wd.buildings = n;
            if (k.out) {
                wd.ring = outFrom[k.seg];
                wd.code = std::string(LevelCode(lb.level)) + "-QX-" + SegmentCode(wd.segment);
            } else {
                wd.ring = k.ring;
                wd.band = Band(k.band);
                // The most common valid tag; ties and untagged wards fall back to the level's list, deterministically.
                int best = 0;
                for (const auto& [tag, c] : tags[k])
                    if (c > best) { best = c; wd.type = tag; }
                if (wd.type.empty()) wd.type = types[size_t(k.ring * 8 + k.seg + k.band * 3) % types.size()];
                wd.code = std::string(LevelCode(lb.level)) + "-Q" + std::to_string(k.ring) +
                          (k.ring ? std::string("-") + SegmentCode(wd.segment) : std::string()) + "-" + Upper(wd.type) + "-" + BandCode(wd.band);
            }
            out.push_back(wd);
        }

        // Neighbours, crowd scale and the populated set, within this level.
        std::vector<int> wardSizes;
        for (size_t i = first; i < out.size(); ++i) wardSizes.push_back(out[i].buildings);
        const double typical = std::max(1.0, Median(wardSizes));
        std::vector<size_t> byDensity;
        for (size_t i = first; i < out.size(); ++i) {
            out[i].id = WardId(i);
            out[i].crowdScale = float(std::clamp(out[i].buildings / typical, 0.25, 3.0));
            if (!out[i].outskirts) byDensity.push_back(i);
        }
        for (size_t i = first; i < out.size(); ++i)
            for (size_t j = first; j < out.size(); ++j) {
                if (i == j) continue;
                const Ward &a = out[i], &b = out[j];
                bool near = false;
                if (a.outskirts || b.outskirts) {
                    if (a.outskirts && b.outskirts) near = SegAdjacent(a.segment, b.segment);
                    else {
                        const Ward& o = a.outskirts ? a : b;
                        const Ward& in = a.outskirts ? b : a;
                        near = in.segment == o.segment && in.ring == o.ring - 1;
                    }
                } else if (a.ring == b.ring && a.segment == b.segment) {
                    near = int(a.band) - int(b.band) == 1 || int(b.band) - int(a.band) == 1;
                } else if (a.band == b.band) {
                    if (a.ring == b.ring) near = SegAdjacent(a.segment, b.segment);
                    else if (a.ring + 1 == b.ring || b.ring + 1 == a.ring) {
                        const Ward& inner = a.ring < b.ring ? a : b;
                        const Ward& outer = a.ring < b.ring ? b : a;
                        near = inner.ring == 0 || inner.segment == outer.segment;
                    }
                }
                if (near) out[i].neighbours.push_back(out[j].id);
            }
        std::sort(byDensity.begin(), byDensity.end(), [&](size_t a, size_t b) {
            return out[a].buildings != out[b].buildings ? out[a].buildings > out[b].buildings : out[a].code < out[b].code;
        });
        for (size_t k = 0; k < byDensity.size() && int(k) < t.populated_wards_per_level; ++k) out[byDensity[k]].populated = true;
    }
    return out;
}

WardId WardAt(const World& w, District level, double x, double y, double z) {
    const WardFrame* f = nullptr;
    for (const WardFrame& fr : w.wardFrames)
        if (fr.level == level) f = &fr;
    if (!f) return kNone;
    const double dx = x - f->cx, dy = y - f->cy;
    const int ring = RingOf(dx, dy, std::max(1.0, f->ringWidth));
    const Segment seg = ring == 0 ? Segment::None : SegmentOf(dx, dy);
    if (ring > 0 && ring >= f->outFrom[int(seg)]) {
        for (const Ward& wd : w.wards)
            if (wd.level == level && wd.outskirts && wd.segment == seg) return wd.id;
        return kNone;
    }
    const double rel = (z - f->minZ) / std::max(1e-6, f->maxZ - f->minZ);
    const int band = rel < 1.0 / 3.0 ? 0 : rel < 2.0 / 3.0 ? 1 : 2;
    WardId best = kNone;
    int bestGap = 99;
    for (const Ward& wd : w.wards) {
        if (wd.level != level || wd.outskirts || wd.ring != ring || wd.segment != seg) continue;
        const int gap = std::abs(int(wd.band) - band);
        if (gap < bestGap) { bestGap = gap; best = wd.id; }  // wards are in band order: ties go to the lower band
    }
    return best;
}

void StandInCity(const Tuning& t, uint64_t seed, std::vector<LevelBounds>* levels, std::vector<BuildingInfo>* buildings) {
    Rng rng(seed ^ 0x57a2d5c1e7ab3f09ULL, 0x5eed0ba5e);
    const double width = std::max(1.0, t.ward_ring_width_m);
    const double dense = width * std::max(1, t.ward_sim_rings);  // the built-up city
    const double edge = dense * 1.5;                              // the thin edge beyond it
    for (int d = 0; d < kDistricts; ++d) {
        LevelBounds lb;
        lb.level = District(d);
        lb.minX = -edge; lb.maxX = edge; lb.minY = -edge; lb.maxY = edge;
        lb.minZ = 0; lb.maxZ = 120;
        levels->push_back(lb);
        const auto& types = WardTypes(lb.level);
        // Each (ring, segment) has a dominant type; most of its buildings carry it.
        std::map<std::pair<int, int>, std::string> plan;
        for (int i = 0; i < t.ward_sim_buildings; ++i) {
            BuildingInfo b;
            b.level = lb.level;
            const bool thin = rng.Chance(0.08);
            double r;
            do {
                // Dense inside the built-up radius (more at the centre), sparse out to the edge.
                r = thin ? rng.Uniform(dense, edge) : dense * (0.15 + 0.85 * rng.Unit()) * rng.Unit() + dense * 0.02;
            } while (r >= edge);
            const double ang = rng.Uniform(0.0, 6.283185307179586);
            // Fixed directions instead of sin/cos keep it exact on every compiler: 16 of them, plus jitter.
            static const double dirs[16][2] = {{0, 1}, {0.3827, 0.9239}, {0.7071, 0.7071}, {0.9239, 0.3827}, {1, 0},
                                               {0.9239, -0.3827}, {0.7071, -0.7071}, {0.3827, -0.9239}, {0, -1},
                                               {-0.3827, -0.9239}, {-0.7071, -0.7071}, {-0.9239, -0.3827}, {-1, 0},
                                               {-0.9239, 0.3827}, {-0.7071, 0.7071}, {-0.3827, 0.9239}};
            const int k = int(ang / 6.283185307179586 * 16.0) % 16;
            const double jitter = rng.Uniform(-0.15, 0.15);
            b.x = r * (dirs[k][0] + jitter * dirs[(k + 4) % 16][0]);
            b.y = r * (dirs[k][1] + jitter * dirs[(k + 4) % 16][1]);
            b.z = rng.Uniform(lb.minZ, lb.maxZ);
            const int ring = RingOf(b.x, b.y, width);
            const int seg = ring == 0 ? 0 : int(SegmentOf(b.x, b.y));
            auto& dom = plan[{ring, seg}];
            if (dom.empty()) dom = rng.Pick(types);
            b.tag = rng.Chance(0.75) ? dom : rng.Pick(types);
            buildings->push_back(b);
        }
    }
}

std::vector<std::pair<Occupation, int>> CrowdMix(const World& w, WardId id) {
    std::vector<std::pair<Occupation, int>> out;
    const Ward* wd = w.W(id);
    if (!wd) return out;
    const TypeInfo* ti = TypeOf(wd->type);
    for (int j = 0; j < int(Occupation::Count); ++j) {
        // The type sets the trade; the level's own mix is the background (every ward has a few labourers).
        int weight = (ti ? ti->jobs[j] * 10 : 0) + detail::LevelJobWeight(wd->level, Occupation(j)) / 3;
        if (wd->outskirts && (Occupation(j) == Occupation::Labourer || Occupation(j) == Occupation::Fence)) weight += 15;
        // The core is watched; the outer rings and the outskirts are not.
        if (Occupation(j) == Occupation::Enforcer && (int(wd->level) < int(District::Docks) || wd->outskirts)) weight = 0;
        if (Occupation(j) == Occupation::Enforcer && wd->ring == 0) weight += 5;
        if (weight > 0) out.push_back({Occupation(j), weight});
    }
    return out;
}

namespace detail {

int JobFit(const World& w, const Ward& wd, const Persona& p) {
    const TypeInfo* ti = TypeOf(wd.type);
    int fit = ti ? ti->jobs[int(p.job)] * 3 : 0;
    if (ti && p.faction != kNone) {
        const FactionId lean = ti->lean == kAshgate ? w.ashgate : ti->lean == kUnion ? w.union_
                             : ti->lean == kMeridian ? w.meridian : ti->lean == kQuietHand ? w.quietHand : kNone;
        if (lean != kNone && p.faction == lean) fit += 4;
    }
    return fit;
}

namespace {
/** The best populated ward of the persona's level: the trade fits, family is there, and it isn't full. */
WardId BestWard(const World& w, const Persona& p, const std::map<WardId, int>& load) {
    WardId best = kNone;
    int bestScore = -1000000;
    for (const Ward& wd : w.wards) {
        if (wd.level != p.district || !wd.populated) continue;
        int score = JobFit(w, wd, p) * 10;
        const auto l = load.find(wd.id);
        score -= (l == load.end() ? 0 : l->second) * 3;
        for (const auto& [other, tie] : p.ties)
            if (tie.kind == TieKind::Family)
                if (const Persona* o = w.P(other); o && o->AtLarge() && o->ward == wd.id) { score += 40; break; }
        if (score > bestScore) { bestScore = score; best = wd.id; }
    }
    return best;
}
} // namespace

void SetUpWards(World& w, std::vector<Ward> wards) {
    w.wards = std::move(wards);
    w.promotionsPool = w.tuning.promotions_pool;
    for (Persona& p : w.personas) p.ward = kNone;
    SettleWards(w);
}

void SettleWards(World& w) {
    std::map<WardId, int> load;
    for (const Persona& p : w.personas)
        if (p.AtLarge() && p.ward != kNone) ++load[p.ward];
    for (Persona& p : w.personas) {
        if (!p.AtLarge()) continue;
        const Ward* cur = w.W(p.ward);
        if (cur && cur->level == p.district && cur->populated) continue;
        if (cur) --load[p.ward];
        p.ward = BestWard(w, p, load);
        if (p.ward != kNone) ++load[p.ward];
    }
}

void SettleWard(World& w, Persona& p) {
    const Ward* cur = w.W(p.ward);
    if (cur && cur->level == p.district && cur->populated) return;
    std::map<WardId, int> load;
    for (const Persona& o : w.personas)
        if (o.AtLarge() && o.ward != kNone && o.id != p.id) ++load[o.ward];
    p.ward = BestWard(w, p, load);
}

WardId BelievedWard(const World& w, const Rumour& r, RumourId id, PersonaId believer, District where, bool distorted) {
    if (!distorted && r.ward != kNone && w.W(r.ward) && w.W(r.ward)->level == where) return r.ward;
    // A wrong version names some ward of the level it points at: the same one every time it's told.
    std::vector<WardId> options;
    for (const Ward& wd : w.wards)
        if (wd.level == where && wd.populated) options.push_back(wd.id);
    if (options.empty()) return kNone;
    return options[Mix(uint64_t(id) * 1315423911ULL ^ uint64_t(uint32_t(believer))) % options.size()];
}

CrowdMember MakeCrowdMember(const World& w, WardId ward, uint32_t slot) {
    CrowdMember c;
    c.ward = ward;
    c.slot = slot;
    const Ward* wd = w.W(ward);
    if (!wd) return c;
    // The same ward and slot give the same person every visit: seeded by the world, the ward code and the slot.
    uint64_t h = w.seed;
    for (char ch : wd->code) h = Mix(h ^ uint64_t(uint8_t(ch)));
    c.key = Mix(h ^ (uint64_t(slot) << 20) ^ 0xc0ffee);
    // Someone promoted from this spot who is gone for good (captured, dead, fled) doesn't come back to it:
    // a new stranger stands there. A faded one does come back, as themselves.
    for (auto it = w.promotedFrom.find(c.key); it != w.promotedFrom.end(); it = w.promotedFrom.find(c.key)) {
        const LifeState life = w.personas[it->second].life;
        if (life == LifeState::AtLarge || life == LifeState::Faded) break;
        c.key = Mix(c.key ^ 0x5eedc0de);
    }
    Rng rng(c.key, 0xc4a1d);
    const auto mix = CrowdMix(w, ward);
    int total = 0;
    for (const auto& [j, wt] : mix) total += wt;
    int roll = total > 0 ? rng.Range(0, total - 1) : 0;
    for (const auto& [j, wt] : mix) {
        roll -= wt;
        if (roll < 0) { c.job = j; break; }
    }
    c.age = rng.Range(17, 70);
    auto trait = [&] { return float((rng.Unit() + rng.Unit()) * 0.5); };
    c.traits = {trait(), trait(), trait(), trait(), trait(), trait()};
    c.look.coatCut = uint8_t(rng.Range(0, 5));
    c.look.coatColour = uint8_t(rng.Range(0, 6));
    c.look.headgear = uint8_t(rng.Range(0, 6));
    c.look.gait = uint8_t(rng.Range(0, 5));
    c.look.implant = uint8_t(rng.Chance(0.6) ? 0 : rng.Range(1, 5));
    c.look.companion = uint8_t(rng.Chance(0.75) ? 0 : rng.Range(1, 4));
    const TypeInfo* ti = TypeOf(wd->type);
    c.scanLabel = std::string(wd->outskirts ? "drifter" : ti ? ti->scan : ToString(c.job)) + ", no record";
    const auto it = w.promotedFrom.find(c.key);
    if (it != w.promotedFrom.end()) c.promoted = it->second;
    return c;
}

void TickWards(World& w) {
    const Tuning& t = w.tuning;
    w.promotionsPool = std::min(t.promotions_pool, w.promotionsPool + t.promotions_pool_refill);
    // A ward over its resident cap lets promoted residents Ren stopped dealing with fade back into the crowd.
    // Never anyone with a grudge, a debt to Ren, a strong tie, or a part in a contract.
    std::set<PersonaId> inContracts;
    for (const Bounty& b : w.bounties)
        if (b.state == BountyState::Posted || b.state == BountyState::Accepted) { inContracts.insert(b.mark); inContracts.insert(b.requesterPersona); }
    std::map<WardId, std::vector<PersonaId>> residents;
    for (const Persona& p : w.personas)
        if (p.AtLarge() && p.ward != kNone) residents[p.ward].push_back(p.id);
    const int forget = t.resident_forget_days * std::max(1, t.shifts_per_day);
    for (auto& [ward, ids] : residents) {
        int over = int(ids.size()) - t.residents_per_ward;
        if (over <= 0) continue;
        std::vector<PersonaId> faders;
        for (PersonaId id : ids) {
            const Persona& p = w.personas[id];
            if (!p.promoted || p.protectedCanon || inContracts.count(id)) continue;
            if (w.shift - p.lastRenContactShift < forget || p.grudgeRen > 0.3f || p.swornAgainstRen) continue;
            bool strongTie = false;
            for (const auto& [other, tie] : p.ties)
                if (other == kRen || tie.affinity > 0.5f || tie.affinity < -0.5f) strongTie = true;
            if (!strongTie) faders.push_back(id);
        }
        std::sort(faders.begin(), faders.end(), [&](PersonaId a, PersonaId b) {
            return w.personas[a].lastRenContactShift != w.personas[b].lastRenContactShift
                       ? w.personas[a].lastRenContactShift < w.personas[b].lastRenContactShift : a < b;
        });
        for (PersonaId id : faders) {
            if (over-- <= 0) break;
            Persona& p = w.personas[id];
            RemoveFromPlay(w, id, LifeState::Faded);
            WorldEvent e;
            e.kind = EventKind::Faded;
            e.scale = Scale::Personal;
            e.district = p.district;
            e.a = id;
            Emit(w, e);
        }
    }
}

FactionId LeanFaction(const World& w, const Ward& wd) {
    const TypeInfo* ti = TypeOf(wd.type);
    if (!ti) return kNone;
    switch (ti->lean) {
    case kAshgate: return w.ashgate;
    case kUnion: return w.union_;
    case kMeridian: return w.meridian;
    case kQuietHand: return w.quietHand;
    default: return kNone;
    }
}

} // namespace detail
} // namespace morpheus
