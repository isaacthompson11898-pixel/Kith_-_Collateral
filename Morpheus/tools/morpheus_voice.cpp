// morpheus_voice: text test harness for story lines and crowd barks (VOICE.md).
//
//   morpheus_voice --seed 11 --days 60 --emit requests.jsonl
//       Runs a world (Ren works contracts, then accepts one), builds the story arc of the accepted contract
//       and the top posted one, plus crowd barks, and writes one model request per line.
//   morpheus_voice --seed 11 --days 60 --check results.tsv [--story story.md]
//       Rebuilds the same world (deterministic), checks every generated line, prints each arc as a
//       branching story with its lines, and reports pass rate, fallback rate and speed. --story also
//       writes the storyboard as markdown (the two best lines per node, rendered).
//
// The model runs between the two steps (tools/voice_run.py against a llama.cpp server). This tool never
// calls a model.
#include "morpheus/Story.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace morpheus;

namespace {

struct Args {
    uint64_t seed = 11;
    int days = 60, levels = 2;
    size_t crowd = 6, posted = 1;
    std::string emit, check, story;
};

int Usage() {
    std::fprintf(stderr, "usage: morpheus_voice [--seed N] [--days N] [--levels N] [--crowd N] [--posted N] "
                         "(--emit FILE | --check FILE [--story FILE])\n");
    return 2;
}

/** Ren works the board so the crowd has something to say about him: take a contract, close it two days later. */
void Play(Simulation& sim, int days, int levels) {
    BountyId current = kNone;
    int acceptedDay = 0, closed = 0;
    for (int d = 0; d < days; ++d) {
        sim.AdvanceDays(1);
        if (current == kNone) {
            const auto board = sim.Board(levels);
            if (!board.empty() && sim.Accept(board.front()->id)) { current = board.front()->id; acceptedDay = d; }
        } else if (d - acceptedDay >= 2) {
            static const Outcome cycle[] = {Outcome::CapturedAlive, Outcome::Killed, Outcome::CapturedAlive, Outcome::ReleasedForBribe};
            ResolveContext ctx;
            ctx.witnessed = true;
            sim.Resolve(current, cycle[closed++ % 4], ctx);
            current = kNone;
        }
    }
    const auto board = sim.Board(levels);
    if (current == kNone && !board.empty()) sim.Accept(board.front()->id);
}

/** One line to generate, with where it sits for the report. */
struct Job {
    std::string key;
    PersonaId speaker = kNone;
    LineSpec spec;
    int arc = -1, node = -1;
};

struct Plan {
    std::vector<StoryArc> arcs;
    std::vector<Job> jobs;
    StoryCast cast;
};

Plan Build(const Simulation& sim, const Args& a) {
    Plan p;
    p.arcs = ArcsToVoice(sim, a.levels, a.posted, &p.cast);
    for (size_t i = 0; i < p.arcs.size(); ++i)
        for (const StoryNode& n : p.arcs[i].nodes)
            p.jobs.push_back({"arc" + std::to_string(p.arcs[i].bounty) + ":" + std::to_string(n.id), n.speaker, n.line, int(i), n.id});
    // Crowd: people outside the stories, capped per level by tuning (crowd_voices_per_level), and in total by --crowd.
    const std::vector<PersonaId> crowd = CrowdVoices(sim, a.levels, p.cast);
    for (size_t i = 0; i < crowd.size() && i < a.crowd; ++i)
        for (const LineSpec& s : CrowdBarks(sim, crowd[i]))
            p.jobs.push_back({"bark:" + std::to_string(crowd[i]) + ":" + s.kind, crowd[i], s, -1, -1});
    return p;
}

int Emit(const Simulation& sim, const Args& a) {
    std::ofstream out(a.emit);
    if (!out) { std::fprintf(stderr, "cannot write %s\n", a.emit.c_str()); return 1; }
    const Plan p = Build(sim, a);
    size_t sent = 0;
    for (const Job& j : p.jobs) {
        if (j.spec.templated) continue;  // authored only: nothing to ask the model
        ++sent;
        const SpeakerCard c = BuildSpeaker(sim, j.speaker);
        const VoicePrompt vp = BuildPrompt(c, j.spec);
        out << "{\"key\":\"" << j.key << "\",\"persona\":\"" << JsonEscape(c.name) << "\",\"kind\":\"" << j.spec.kind
            << "\",\"n\":" << vp.variants << ",\"candidates\":" << vp.candidates << ",\"max_tokens\":" << vp.maxTokens
            << ",\"seed\":" << (vp.seed % 2147483647ull) << ",\"system\":\"" << JsonEscape(vp.system) << "\",\"user\":\""
            << JsonEscape(vp.user) << "\",\"schema\":" << vp.jsonSchema << "}\n";
    }
    std::map<District, size_t> perLevel;
    for (const auto& [d, ids] : p.cast.cast) perLevel[d] = ids.size();
    std::printf("%zu requests, %zu authored slots (%zu story arcs, crowd of %zu) -> %s\n", sent, p.jobs.size() - sent, p.arcs.size(),
                std::min(a.crowd, CrowdVoices(sim, a.levels, p.cast).size()), a.emit.c_str());
    std::printf("  story cast: %zu of %d, in %zu active stor%s (story_active_max %d)\n", p.cast.Total(),
                sim.GetWorld().tuning.story_cast_max, p.arcs.size(), p.arcs.size() == 1 ? "y" : "ies",
                sim.GetWorld().tuning.story_active_max);
    for (const auto& [d, n] : perLevel) std::printf("    on %s: %zu\n", ToString(d), n);
    return 0;
}

std::vector<std::string> SplitTabs(const std::string& s) {
    std::vector<std::string> v;
    size_t start = 0;
    for (;;) {
        const size_t t = s.find('\t', start);
        v.push_back(s.substr(start, t == std::string::npos ? std::string::npos : t - start));
        if (t == std::string::npos) return v;
        start = t + 1;
    }
}

struct Got {
    std::vector<std::pair<std::string, LineReject>> lines;
    bool parsed = false;
};

int Check(const Simulation& sim, const Args& a) {
    std::ifstream in(a.check);
    if (!in) { std::fprintf(stderr, "cannot read %s\n", a.check.c_str()); return 1; }
    const Plan p = Build(sim, a);
    std::map<std::string, const Job*> byKey;
    for (const Job& j : p.jobs) byKey[j.key] = &j;
    const NameIndex names = BuildNameIndex(sim.GetWorld());

    std::map<std::string, Got> got;
    std::map<std::string, int> rejects;
    int lines = 0, passed = 0, requests = 0, unknown = 0;
    double wall = 0, promptMs = 0, genMs = 0, ctok = 0, ptok = 0;
    std::set<std::string> distinct;
    std::string row;
    while (std::getline(in, row)) {
        const auto f = SplitTabs(row);  // key, wall s, prompt ms, gen ms, prompt tokens, completion tokens, reply
        if (f.size() < 7) continue;
        const auto it = byKey.find(f[0]);
        if (it == byKey.end()) { ++unknown; continue; }
        ++requests;
        wall += std::atof(f[1].c_str());
        promptMs += std::atof(f[2].c_str());
        genMs += std::atof(f[3].c_str());
        ptok += std::atof(f[4].c_str());
        ctok += std::atof(f[5].c_str());
        const Job& j = *it->second;
        const SpeakerCard c = BuildSpeaker(sim, j.speaker);
        Got& g = got[f[0]];
        bool ok = false;
        for (const auto& line : ParseLines(f[6], &ok)) {
            const LineReject r = CheckLine(c, j.spec, line, names);
            g.lines.push_back({line, r});
            ++lines;
            if (r == LineReject::None) { ++passed; distinct.insert(line); }
            else ++rejects[ToString(r)];
        }
        g.parsed = ok;
    }

    int full = 0, partial = 0, none = 0;
    auto good = [&](const Job& j) {
        std::vector<std::string> out;
        for (const auto& [l, r] : got[j.key].lines)
            if (r == LineReject::None) out.push_back(l);
        return out;
    };
    for (const Job& j : p.jobs) {
        if (!got.count(j.key)) continue;
        const size_t n = good(j).size();
        if (n >= size_t(j.spec.variants)) ++full;
        else if (n > 0) ++partial;
        else ++none;
    }

    std::ofstream md;
    if (!a.story.empty()) md.open(a.story);
    auto both = [&](const std::string& s) {
        std::fputs(s.c_str(), stdout);
        if (md) md << s;
    };
    char buf[512];
    for (size_t ai = 0; ai < p.arcs.size(); ++ai) {
        const StoryArc& arc = p.arcs[ai];
        const Bounty& b = sim.GetWorld().bounties[arc.bounty];
        std::snprintf(buf, sizeof buf, "\n## Contract %d (%s): a story about %s\n\n", arc.bounty, ToString(b.state), ThemeQuestion(arc.theme));
        both(buf);
        both(RenderLine(arc.premise, {{"{mark}", sim.GetWorld().personas[b.mark].name}}) + " Theme: " + ToString(arc.theme) + ".\n\n");
        for (const StoryNode& n : arc.nodes) {
            const SpeakerCard c = BuildSpeaker(sim, n.speaker);
            std::snprintf(buf, sizeof buf, "### Node %d%s: %s, %s %s (%s, %s), %s\n", n.id, n.id == arc.entry ? " (entry)" : "",
                          ToString(n.beat), ToString(n.role), c.name.c_str(), c.pronouns.c_str(), c.job.c_str(), n.stance.c_str());
            both(buf);
            both("Intent: " + RenderLine(n.line.intent, n.line.fills) + "\n\n");
            const std::string key = "arc" + std::to_string(arc.bounty) + ":" + std::to_string(n.id);
            int shown = 0;
            if (n.line.templated) {
                for (const std::string& t : TemplateLines(n.line))
                    if (shown++ < 2) both("- (authored) \"" + RenderLine(t, n.line.fills) + "\"\n");
                shown = std::max(shown, 1);
            }
            for (const auto& [l, r] : got[key].lines) {
                if (r == LineReject::None) {
                    if (shown++ < 2) both("- \"" + RenderLine(l, n.line.fills) + "\"\n");
                    else std::printf("  (spare) %s\n", RenderLine(l, n.line.fills).c_str());
                } else std::printf("  [%s] %s\n", ToString(r), l.c_str());
            }
            if (shown == 0) {
                const auto t = TemplateLines(n.line);
                both(t.empty() ? std::string("- (no line: needs an authored template)\n")
                               : "- (template, nothing passed) \"" + RenderLine(t.front(), n.line.fills) + "\"\n");
            }
            for (const Branch& br : n.branches) {
                std::snprintf(buf, sizeof buf, "  -> [%s] %s%s\n", ToString(br.activity), br.label.c_str(),
                              br.next >= 0 ? (" (node " + std::to_string(br.next) + ")").c_str() : " (ends)");
                both(buf);
            }
            both("\n");
        }
    }
    both("\n## Crowd barks\n\n");
    PersonaId last = kNone;
    for (const Job& j : p.jobs) {
        if (j.arc >= 0 || (!got.count(j.key) && !j.spec.templated)) continue;
        const SpeakerCard c = BuildSpeaker(sim, j.speaker);
        if (j.speaker != last) {
            both("**" + c.name + "** (" + c.pronouns + ", " + c.job + ", " + c.level + "; " + c.mood + ")\n\n");
            last = j.speaker;
        }
        int shown = 0;
        if (j.spec.templated)
            for (const std::string& t : TemplateLines(j.spec))
                if (shown++ < 2) both("- " + j.spec.kind + ": (authored) \"" + RenderLine(t, j.spec.fills) + "\"\n");
        for (const auto& [l, r] : got[j.key].lines) {
            if (r == LineReject::None) { if (shown++ < 2) both("- " + j.spec.kind + ": \"" + RenderLine(l, j.spec.fills) + "\"\n"); }
            else std::printf("  [%s] %s\n", ToString(r), l.c_str());
        }
        if (shown == 0) both("- " + j.spec.kind + ": (template)\n");
    }

    std::printf("\n%d requests, %d lines, %d passed (%.0f%%), %zu distinct passing lines, %d unknown keys\n", requests, lines,
                passed, lines ? 100.0 * passed / lines : 0.0, distinct.size(), unknown);
    std::printf("lines filled: %d full, %d short of variants, %d fall back to the template (%.0f%%)\n", full, partial, none,
                requests ? 100.0 * none / requests : 0.0);
    for (const auto& [why, n] : rejects) std::printf("  rejected %-20s %d\n", why.c_str(), n);
    if (requests)
        std::printf("time: %.2f s wall per request (prompt %.2f s + generation %.2f s), %.1f s per filled line, "
                    "%.0f prompt tokens and %.0f output tokens per request, %.1f output tokens/s\n",
                    wall / requests, promptMs / 1000 / requests, genMs / 1000 / requests, (full + partial) ? wall / (full + partial) : 0.0,
                    ptok / requests, ctok / requests, genMs > 0 ? ctok / (genMs / 1000) : 0.0);
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    Args a;
    for (int i = 1; i < argc; ++i) {
        const std::string k = argv[i];
        auto next = [&]() -> const char* { return i + 1 < argc ? argv[++i] : nullptr; };
        const char* v = nullptr;
        if (k == "--seed" && (v = next())) a.seed = std::strtoull(v, nullptr, 10);
        else if (k == "--days" && (v = next())) a.days = std::atoi(v);
        else if (k == "--levels" && (v = next())) a.levels = std::atoi(v);
        else if (k == "--crowd" && (v = next())) a.crowd = size_t(std::atoi(v));
        else if (k == "--posted" && (v = next())) a.posted = size_t(std::atoi(v));
        else if (k == "--emit" && (v = next())) a.emit = v;
        else if (k == "--check" && (v = next())) a.check = v;
        else if (k == "--story" && (v = next())) a.story = v;
        else return Usage();
    }
    if (a.emit.empty() == a.check.empty()) return Usage();
    Simulation sim(a.seed);
    Play(sim, a.days, a.levels);
    return a.emit.empty() ? Check(sim, a) : Emit(sim, a);
}
