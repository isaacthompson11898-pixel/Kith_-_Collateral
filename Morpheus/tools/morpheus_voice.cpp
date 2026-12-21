// morpheus_voice: text test harness for NPC lines (VOICE.md).
//
//   morpheus_voice --seed 11 --days 60 --count 12 --emit requests.jsonl
//       Runs a world (Ren takes contracts so rumours about Ren exist), picks the personas who most need
//       lines and writes one model request per (persona, slot).
//   morpheus_voice --seed 11 --days 60 --count 12 --check results.tsv
//       Rebuilds the same world (deterministic), checks every generated line against its card and
//       prints a report: each line with its verdict, pass rate, reject reasons, speed.
//
// The model is run between the two steps by tools/voice_run.py against a llama.cpp server. This tool
// never calls a model, so it builds and runs anywhere.
#include "morpheus/Voice.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace morpheus;

namespace {

struct Args {
    uint64_t seed = 11;
    int days = 60;
    int levels = 2;
    size_t count = 12;
    std::string emit, check;
};

int Usage() {
    std::fprintf(stderr, "usage: morpheus_voice [--seed N] [--days N] [--levels N] [--count N] (--emit FILE | --check FILE)\n");
    return 2;
}

/** Ren works the board so the crowd has something to say about Ren: take a contract, close it two days later. */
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
    // Leave one contract accepted, so its mark and witnesses are the top of the queue.
    const auto board = sim.Board(levels);
    if (current == kNone && !board.empty()) sim.Accept(board.front()->id);
}

std::string Key(PersonaId id, VoiceSlot s) { return std::to_string(id) + ":" + ToString(s); }

int Emit(const Simulation& sim, const Args& a) {
    std::ofstream out(a.emit);
    if (!out) { std::fprintf(stderr, "cannot write %s\n", a.emit.c_str()); return 1; }
    int n = 0;
    for (PersonaId id : VoicePriority(sim, a.count)) {
        const PersonaCard card = BuildCard(sim, id);
        for (VoiceSlot s : SlotsFor(sim, id)) {
            const VoicePrompt p = BuildPrompt(card, s);
            out << "{\"key\":\"" << Key(id, s) << "\",\"persona\":\"" << JsonEscape(card.name) << "\",\"slot\":\""
                << ToString(s) << "\",\"n\":" << p.variants << ",\"max_tokens\":" << p.maxTokens << ",\"system\":\""
                << JsonEscape(p.system) << "\",\"user\":\"" << JsonEscape(p.user) << "\",\"schema\":" << p.jsonSchema
                << ",\"card\":" << CardJson(card) << "}\n";
            ++n;
        }
    }
    std::printf("%d requests for %zu personas -> %s\n", n, a.count, a.emit.c_str());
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

int CountWords(const std::string& s) {
    std::istringstream in(s);
    std::string w;
    int n = 0;
    while (in >> w) ++n;
    return n;
}

int Check(const Simulation& sim, const Args& a) {
    std::ifstream in(a.check);
    if (!in) { std::fprintf(stderr, "cannot read %s\n", a.check.c_str()); return 1; }
    std::map<std::string, std::pair<PersonaId, VoiceSlot>> keys;
    for (PersonaId id : VoicePriority(sim, a.count))
        for (VoiceSlot s : SlotsFor(sim, id)) keys[Key(id, s)] = {id, s};

    const NameIndex names = BuildNameIndex(sim.GetWorld());
    std::map<std::string, int> rejects;
    int lines = 0, passed = 0, requests = 0, badJson = 0, unknown = 0, words = 0, filled = 0, partial = 0;
    double seconds = 0, completionTokens = 0;
    std::string row;
    PersonaId lastPersona = kNone;
    while (std::getline(in, row)) {
        if (row.empty()) continue;
        const auto f = SplitTabs(row);  // key, seconds, prompt tokens, completion tokens, reply
        if (f.size() < 5) continue;
        auto it = keys.find(f[0]);
        if (it == keys.end()) { ++unknown; continue; }
        ++requests;
        seconds += std::atof(f[1].c_str());
        completionTokens += std::atof(f[3].c_str());
        const auto [id, slot] = it->second;
        const PersonaCard card = BuildCard(sim, id);
        if (id != lastPersona) {
            std::printf("\n%s (%s, %s) - %s\n", card.name.c_str(), card.job.c_str(), card.level.c_str(), card.viewOfRen.c_str());
            lastPersona = id;
        }
        bool ok = false;
        const auto got = ParseLines(f[4], &ok);
        if (!ok || got.empty()) {
            ++badJson;
            std::printf("  %-15s [bad reply] %s\n", ToString(slot), f[4].substr(0, 120).c_str());
            continue;
        }
        int good = 0;
        for (const auto& line : got) {
            ++lines;
            words += CountWords(line);
            const LineReject r = CheckLine(card, slot, line, names);
            if (r == LineReject::None) { ++passed; ++good; }
            else ++rejects[ToString(r)];
            std::printf("  %-15s %-15s %s\n", ToString(slot), r == LineReject::None ? "ok" : ToString(r), line.c_str());
        }
        if (good >= Spec(slot).variants) ++filled;
        else if (good > 0) ++partial;
    }
    std::printf("\n%d requests, %d lines, %d passed (%.0f%%), %d unparseable replies, %d unknown keys\n", requests, lines,
                passed, lines ? 100.0 * passed / lines : 0.0, badJson, unknown);
    std::printf("slots: %d full, %d short of variants, %d fall back to the template\n", filled, partial, requests - filled - partial);
    for (const auto& [why, n] : rejects) std::printf("  rejected %-15s %d\n", why.c_str(), n);
    if (seconds > 0)
        std::printf("speed: %.1f output tokens/s, %.2f s per request, %.2f tokens per spoken word\n", completionTokens / seconds,
                    seconds / std::max(requests, 1), words ? completionTokens / words : 0.0);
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
        else if (k == "--count" && (v = next())) a.count = size_t(std::atoi(v));
        else if (k == "--emit" && (v = next())) a.emit = v;
        else if (k == "--check" && (v = next())) a.check = v;
        else return Usage();
    }
    if (a.emit.empty() == a.check.empty()) return Usage();
    Simulation sim(a.seed);
    Play(sim, a.days, a.levels);
    return a.emit.empty() ? Check(sim, a) : Emit(sim, a);
}
