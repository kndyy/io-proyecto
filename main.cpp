#include "transport.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

using namespace io1;

struct Config {
    std::string input;
    std::string txt;
    std::string fromTxt;
    std::uint64_t seed = 20261106;
    int maxEvals = 1000;
    std::string transportStart = "slots";
    long double transportStartWeight = 0;
    bool transportSpt = false;
    int transportRebuild = 0;
    long double transportTemperature = 0.5L;
    int transportCycle = 50000;
    bool transportAssignment = false;
    bool transportLns = false;
    int transportDestroy = 4;
    int transportRepair = 32;
    int transportWindow = 0;
    bool transportRequestScan = false;
    bool selfTest = false;
};

static std::string txtLocation(const Instance& in, int index) {
    if (index == in.o) return "o";
    if (index == in.f) return "f";
    for (int j = 0; j < in.m; ++j) {
        if (index == in.alpha[j]) return "a" + std::to_string(j + 1);
        if (index == in.beta[j]) return "b" + std::to_string(j + 1);
    }
    return in.locationNames[index];
}

static void writeTxt(const Instance& in, const Outcome& outcome, const std::string& path) {
    const auto& log = outcome.result.log;
    std::vector<int> orders(log.size(), 0);
    std::vector<int> machineOrders(in.m, 0);
    std::vector<int> agvOrders(in.K, 0);
    for (std::size_t i = 0; i < log.size(); ++i) {
        if (log[i].type == LogType::Process) orders[i] = ++machineOrders[log[i].resource];
        else orders[i] = ++agvOrders[log[i].resource];
    }
    std::ofstream file(path);
    file << "recurso;orden;accion;lote;ubicacion;destino;inicio\n";
    file << std::fixed << std::setprecision(12);
    for (int j = 0; j < in.m; ++j)
        for (std::size_t i = 0; i < log.size(); ++i) {
            const auto& e = log[i];
            if (e.type != LogType::Process || e.resource != j) continue;
            file << "M" << j + 1 << ';' << orders[i] << ";PROCESS;"
                 << in.lots[e.lot].id << ";;;" << e.start << '\n';
        }
    for (int k = 0; k < in.K; ++k)
        for (std::size_t i = 0; i < log.size(); ++i) {
            const auto& e = log[i];
            if (e.type == LogType::Process || e.resource != k) continue;
            file << "AGV" << k + 1 << ';' << orders[i] << ';';
            if (e.type == LogType::Move)
                file << "MOVE;;" << txtLocation(in, e.from) << ';' << txtLocation(in, e.to) << ';' << e.start << '\n';
            else if (e.type == LogType::Pickup)
                file << "PICKUP;" << in.lots[e.lot].id << ';' << txtLocation(in, e.from) << ";;" << e.start << '\n';
            else
                file << "DELIVER;" << in.lots[e.lot].id << ';' << txtLocation(in, e.from) << ";;" << e.start << '\n';
        }
}

int main(int argc, char** argv) {
    try {
        Config config;
        for (int i = 1; i < argc; ++i) {
            std::string arg = argv[i];
            auto value = [&]() {
                if (i + 1 >= argc) throw std::runtime_error("falta valor para " + arg);
                return std::string(argv[++i]);
            };
            if (arg == "--input") config.input = value();
            else if (arg == "--txt") config.txt = value();
            else if (arg == "--from-txt") config.fromTxt = value();
            else if (arg == "--seed") config.seed = std::stoull(value());
            else if (arg == "--max-evals") config.maxEvals = std::stoi(value());
            else if (arg == "--transport-start") config.transportStart = value();
            else if (arg == "--transport-start-weight") config.transportStartWeight = std::stold(value());
            else if (arg == "--transport-spt") config.transportSpt = true;
            else if (arg == "--transport-rebuild") config.transportRebuild = std::stoi(value());
            else if (arg == "--transport-temperature") config.transportTemperature = std::stold(value());
            else if (arg == "--transport-cycle") config.transportCycle = std::stoi(value());
            else if (arg == "--transport-assignment") config.transportAssignment = true;
            else if (arg == "--transport-lns") config.transportLns = true;
            else if (arg == "--transport-destroy") config.transportDestroy = std::stoi(value());
            else if (arg == "--transport-repair") config.transportRepair = std::stoi(value());
            else if (arg == "--transport-window") config.transportWindow = std::stoi(value());
            else if (arg == "--transport-request-scan") config.transportRequestScan = true;
            else if (arg == "--self-test") config.selfTest = true;
            else throw std::runtime_error("argumento desconocido: " + arg);
        }
        if (config.selfTest) {
            Instance in;
            in.n = 1; in.m = 1; in.K = 1; in.C = 1;
            in.o = 0; in.f = 3; in.alpha = {1}; in.beta = {2};
            in.lots = {{1, 'A', 10}};
            in.speed = {{1}};
            in.tau.assign(4, std::vector<long double>(4, 1));
            for (int i = 0; i < 4; ++i) in.tau[i][i] = 0;
            TransportPlan plan{{{0}}, {{0, 1, 3, 4}}};
            TransportEvaluator evaluator(in);
            if (!std::isfinite(evaluator.evaluate(plan))) {
                std::cout << "SELF_TEST_FAIL\n";
                return 1;
            }
            std::cout << "SELF_TEST_OK\n";
            return 0;
        }
        if (config.input.empty()) {
            std::cout << "uso: io1 --input <archivo.io1> --txt <salida.txt> [opciones]\n";
            return 1;
        }
        Instance in = loadInstance(config.input);
        TransportPlan start;
        long long seedEvals = 0;
        if (!config.fromTxt.empty()) {
            start = loadTransportPlan(in, config.fromTxt);
        } else {
            Options initial;
            initial.seed = config.seed;
            initial.maxEvals = 20;
            Outcome seedOutcome = slotTransportSeed(in, initial, config.transportStartWeight);
            start = transportPlan(in, seedOutcome);
            seedEvals = seedOutcome.evals;
        }
        if (config.transportSpt) sortTransportLots(in, start);
        if (config.transportRebuild != 0) {
            if (config.transportRebuild < 1 || config.transportRebuild > 6)
                throw std::runtime_error("reconstruccion desconocida");
            int lag = config.transportRebuild >= 5 ? 0 : (config.transportRebuild - 1) % 2 + 1;
            bool global = config.transportRebuild == 3 || config.transportRebuild == 4 || config.transportRebuild == 6;
            start = buildMilkPlan(in, start.machines, lag, config.seed, global);
        }
        Options remaining;
        remaining.seed = config.seed;
        remaining.maxEvals = std::max(1, config.maxEvals - static_cast<int>(seedEvals));
        TransportSearchConfig search;
        search.temperature = config.transportTemperature;
        search.cycle = config.transportCycle;
        search.assignment = config.transportAssignment;
        search.lns = config.transportLns;
        search.destroySize = config.transportDestroy;
        search.repairWidth = config.transportRepair;
        search.window = config.transportWindow;
        search.requestScan = config.transportRequestScan;
        auto begin = std::chrono::steady_clock::now();
        Outcome outcome = solveTransport(in, std::move(start), remaining, search);
        outcome.evals += seedEvals;
        auto end = std::chrono::steady_clock::now();
        double ms = std::chrono::duration<double, std::milli>(end - begin).count();
        if (!config.txt.empty() && outcome.result.feasible) writeTxt(in, outcome, config.txt);
        std::cout << "RESULT strategy=transport-search"
                  << " feasible=" << (outcome.result.feasible ? 1 : 0)
                  << " mean=" << std::fixed << std::setprecision(6)
                  << (outcome.result.feasible ? outcome.result.mean : -1)
                  << " evals=" << outcome.evals << " cpu_ms=" << ms << '\n';
        return outcome.result.feasible ? 0 : 1;
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << '\n';
        return 1;
    }
}
