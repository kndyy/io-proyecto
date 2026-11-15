#pragma once

#include "instance.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <vector>

namespace io1 {

struct Candidate {
    std::vector<std::vector<int>> sequence;
    bool phaseGlobal = false;
    int phaseBias = 0;
};

enum class LogType { Process, Pickup, Deliver, Move };

struct LogEvent {
    LogType type;
    int resource;
    int lot;
    int from;
    int to;
    long double start;
};

struct Result {
    bool feasible = false;
    long double mean = std::numeric_limits<long double>::infinity();
    long double makespan = 0;
    long double blockedTime = 0;
    long double machineIdleTime = 0;
    long double emptyTravel = 0;
    long double loadedTravel = 0;
    int blockedCount = 0;
    int deliveries = 0;
    std::vector<long double> completion;
    std::vector<long double> processStart;
    std::vector<long double> processEnd;
    std::vector<long double> inboundPickup;
    std::vector<long double> alphaDelivery;
    std::vector<long double> betaPickup;
    std::vector<long double> blockedByMachine;
    std::vector<long double> emptyTravelByAgv;
    std::vector<long double> loadedTravelByAgv;
    std::vector<long double> idleVehicleTimeByAgv;
    std::vector<long double> machineStarvedByMachine;
    std::vector<int> inputTripsByAgv;
    std::vector<int> outputTripsByAgv;
    std::vector<int> inputLotsByAgv;
    std::vector<int> outputLotsByAgv;
    std::vector<LogEvent> log;
};

namespace sim {

constexpr long double EPS = 1e-12L;
constexpr long double RELEASE_GUARD = 1e-8L;

enum class Status { Idle, Processing, Blocked };
enum class Action { PickIn, DropAlpha, PickBeta, DropFinal };

struct Machine {
    Status status = Status::Idle;
    int input = -1;
    int output = -1;
    int current = -1;
    std::size_t nextFeed = 0;
    bool inputReserved = false;
    bool outputReserved = false;
    long double outputSince = 0;
};

struct Step {
    int destination;
    Action action;
    int lot;
};

struct Agv {
    int position = 0;
    bool active = false;
    std::vector<int> load;
    std::vector<int> incoming;
    std::vector<Step> route;
    std::size_t step = 0;
};

struct Event {
    long double time;
    int kind;
    int id;
};

struct EventGreater {
    bool operator()(const Event& a, const Event& b) const {
        if (a.time != b.time) return a.time > b.time;
        if (a.kind != b.kind) return a.kind > b.kind;
        return a.id > b.id;
    }
};

struct PhaseChoice {
    bool output = false;
    std::vector<int> machines;
    long double score = -std::numeric_limits<long double>::infinity();
};

}

inline Result simulate(const Instance& in, const Candidate& candidate, int batchLimit,
                       bool recordLog = true) {
    Result result;
    if (static_cast<int>(candidate.sequence.size()) != in.m || batchLimit < 1 || batchLimit > in.C) return result;
    std::vector<int> seen(in.n);
    for (int j = 0; j < in.m; ++j) for (int lot : candidate.sequence[j]) {
        if (lot < 0 || lot >= in.n || seen[lot]++ || !in.compatible(lot, j)) return result;
    }
    if (std::find(seen.begin(), seen.end(), 0) != seen.end()) return result;
    const long double infinity = std::numeric_limits<long double>::infinity();
    result.completion.assign(in.n, infinity);
    result.processStart.assign(in.n, infinity);
    result.processEnd.assign(in.n, infinity);
    std::vector<sim::Machine> machines(in.m);
    std::vector<sim::Agv> agvs(in.K);
    std::vector<int> alphaMachine(in.locations, -1), betaMachine(in.locations, -1);
    for (int j = 0; j < in.m; ++j) {
        alphaMachine[in.alpha[j]] = j;
        betaMachine[in.beta[j]] = j;
    }
    for (auto& agv : agvs) agv.position = in.o;
    std::priority_queue<sim::Event, std::vector<sim::Event>, sim::EventGreater> events;
    long double now = 0;
    int delivered = 0;

    auto startMachine = [&](int j) {
        auto& m = machines[j];
        int lot = m.input;
        m.input = -1;
        m.current = lot;
        m.status = sim::Status::Processing;
        long double start = now + sim::RELEASE_GUARD;
        long double end = start + in.duration(lot, j);
        result.processStart[lot] = start;
        result.processEnd[lot] = end;
        if (recordLog) result.log.push_back({LogType::Process, j, lot, -1, -1, start});
        events.push({end, 0, j});
    };

    auto eligible = [&](int j, bool output) {
        const auto& m = machines[j];
        if (output) return m.output >= 0 && !m.outputReserved;
        return m.input < 0 && !m.inputReserved && m.nextFeed < candidate.sequence[j].size();
    };
    auto location = [&](int j, bool output) { return output ? in.beta[j] : in.alpha[j]; };
    auto score = [&](int k, const sim::PhaseChoice& route) {
        const long double H = std::max(1.0L, in.medianTau);
        long double time = route.output ? 0 : in.tau[agvs[k].position][in.o];
        int last = route.output ? agvs[k].position : in.o;
        long double benefit = 0;
        for (int j : route.machines) {
            time += in.tau[last][location(j, route.output)];
            const auto& m = machines[j];
            if (route.output) {
                bool work = m.nextFeed < candidate.sequence[j].size() || m.input >= 0 || m.inputReserved;
                benefit += (m.status == sim::Status::Blocked ? 16.0L : 6.0L) * H
                         + (work ? 2.0L : 0.0L) * H
                         + 0.20L * (now - m.outputSince)
                         + static_cast<long double>(candidate.phaseBias) * H;
                benefit -= 0.30L * time;
            } else {
                int lot = candidate.sequence[j][m.nextFeed];
                long double ready = m.status == sim::Status::Idle ? 0
                    : m.status == sim::Status::Processing
                        ? std::max(0.0L, result.processEnd[m.current] - now) : 2 * H;
                benefit += (m.status == sim::Status::Idle ? 10.0L : 5.0L) * H
                         + H / (1.0L + in.duration(lot, j) / H)
                         - static_cast<long double>(candidate.phaseBias) * H;
                benefit -= 0.35L * std::max(0.0L, time - ready);
                if (m.output >= 0) benefit -= 4 * H;
            }
            last = location(j, route.output);
        }
        if (route.output) time += in.tau[last][in.f];
        return (benefit - 1.5L * time) / (H + time);
    };

    auto bestChoice = [&](int k) {
        sim::PhaseChoice best;
        for (bool output : {false, true}) for (int seed = 0; seed < in.m; ++seed) {
            if (!eligible(seed, output)) continue;
            sim::PhaseChoice route;
            route.output = output;
            route.machines.push_back(seed);
            long double value = score(k, route);
            if (value > best.score) { best = route; best.score = value; }
            while (static_cast<int>(route.machines.size()) < batchLimit) {
                int next = -1;
                long double nextScore = -infinity;
                for (int j = 0; j < in.m; ++j) {
                    if (!eligible(j, output) || std::find(route.machines.begin(), route.machines.end(), j) != route.machines.end()) continue;
                    route.machines.push_back(j);
                    long double tested = score(k, route);
                    route.machines.pop_back();
                    if (tested > nextScore) { nextScore = tested; next = j; }
                }
                if (next < 0) break;
                route.machines.push_back(next);
                if (nextScore > best.score) { best = route; best.score = nextScore; }
            }
        }
        return best;
    };

    auto dispatch = [&](int k, const sim::PhaseChoice& choice) {
        auto& agv = agvs[k];
        agv.route.clear();
        agv.incoming.clear();
        agv.load.clear();
        if (choice.output) {
            for (int j : choice.machines) {
                machines[j].outputReserved = true;
                agv.route.push_back({in.beta[j], sim::Action::PickBeta, machines[j].output});
            }
            agv.route.push_back({in.f, sim::Action::DropFinal, -1});
        } else {
            agv.route.push_back({in.o, sim::Action::PickIn, -1});
            for (int j : choice.machines) {
                auto& m = machines[j];
                int lot = candidate.sequence[j][m.nextFeed++];
                m.inputReserved = true;
                agv.incoming.push_back(lot);
                agv.route.push_back({in.alpha[j], sim::Action::DropAlpha, lot});
            }
        }
        agv.step = 0;
        agv.active = true;
        int first = agv.route.front().destination;
        if (recordLog && agv.position != first) result.log.push_back({LogType::Move, k, -1, agv.position, first, now});
        events.push({now + in.tau[agv.position][first] + sim::RELEASE_GUARD, 1, k});
    };

    auto settle = [&]() {
        for (int j = 0; j < in.m; ++j)
            if (machines[j].status == sim::Status::Idle && machines[j].input >= 0) startMachine(j);
        if (candidate.phaseGlobal) {
            while (true) {
                int bestK = -1;
                sim::PhaseChoice best;
                for (int k = 0; k < in.K; ++k) {
                    if (agvs[k].active) continue;
                    auto choice = bestChoice(k);
                    if (choice.machines.empty()) continue;
                    bool tie = std::fabs(choice.score - best.score) <= sim::EPS;
                    if (bestK < 0 || choice.score > best.score + sim::EPS || (tie && k < bestK)) {
                        bestK = k;
                        best = std::move(choice);
                    }
                }
                if (bestK < 0) break;
                dispatch(bestK, best);
            }
        } else {
            for (int k = 0; k < in.K; ++k) {
                if (agvs[k].active) continue;
                auto choice = bestChoice(k);
                if (!choice.machines.empty()) dispatch(k, choice);
            }
        }
    };

    auto arrive = [&](int k) {
        auto& agv = agvs[k];
        const auto step = agv.route[agv.step];
        if (step.action == sim::Action::PickIn) {
            if (recordLog) for (int lot : agv.incoming) result.log.push_back({LogType::Pickup, k, lot, in.o, -1, now});
            agv.load = agv.incoming;
            agv.incoming.clear();
        } else if (step.action == sim::Action::DropAlpha) {
            int j = alphaMachine[step.destination];
            machines[j].input = step.lot;
            machines[j].inputReserved = false;
            agv.load.erase(std::find(agv.load.begin(), agv.load.end(), step.lot));
            if (recordLog) result.log.push_back({LogType::Deliver, k, step.lot, step.destination, -1, now});
        } else if (step.action == sim::Action::PickBeta) {
            auto& m = machines[betaMachine[step.destination]];
            m.output = -1;
            m.outputReserved = false;
            if (m.status == sim::Status::Blocked) {
                m.output = m.current;
                m.current = -1;
                m.status = sim::Status::Idle;
                m.outputSince = now;
            }
            agv.load.push_back(step.lot);
            if (recordLog) result.log.push_back({LogType::Pickup, k, step.lot, step.destination, -1, now});
        } else {
            for (int lot : agv.load) {
                result.completion[lot] = now;
                if (recordLog) result.log.push_back({LogType::Deliver, k, lot, in.f, -1, now});
            }
            delivered += static_cast<int>(agv.load.size());
            agv.load.clear();
        }
        agv.position = step.destination;
        if (++agv.step < agv.route.size()) {
            int to = agv.route[agv.step].destination;
            if (recordLog && agv.position != to) result.log.push_back({LogType::Move, k, -1, agv.position, to, now});
            events.push({now + in.tau[agv.position][to] + sim::RELEASE_GUARD, 1, k});
        } else {
            agv.active = false;
            agv.route.clear();
            agv.step = 0;
        }
    };

    settle();
    while (delivered < in.n && !events.empty()) {
        now = events.top().time;
        std::vector<sim::Event> batch;
        while (!events.empty() && events.top().time <= now + sim::EPS) { batch.push_back(events.top()); events.pop(); }
        std::sort(batch.begin(), batch.end(), [](const sim::Event& a, const sim::Event& b) {
            return a.kind != b.kind ? a.kind < b.kind : a.id < b.id;
        });
        for (const auto& event : batch) {
            if (event.kind == 1) { arrive(event.id); continue; }
            auto& m = machines[event.id];
            if (m.output < 0) {
                m.output = m.current;
                m.current = -1;
                m.status = sim::Status::Idle;
                m.outputSince = now;
            } else m.status = sim::Status::Blocked;
        }
        settle();
    }
    if (delivered != in.n) return result;
    long double sum = 0;
    for (long double value : result.completion) { sum += value; result.makespan = std::max(result.makespan, value); }
    result.feasible = true;
    result.mean = sum / in.n;
    result.deliveries = delivered;
    return result;
}

}
