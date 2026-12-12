// main.cpp - CatOps: Spanish Town (prototype)
//
// A third-person stealth game starring a stray kitten on North 8th Street in
// Baton Rouge's Spanish Town. Her mother was "rescued" by a well-meaning
// neighbourhood cat lover; long-term she'll get Mom back and stop the block
// from becoming a shopping mall. This prototype is just the cat, the street,
// stealth, tools - and a cigarette.
//
// Usage: catops [--1080] [--fullscreen] [--validation] [--demo] [--frames N] [--spawn X Z YAW] [--time T]
#include "game.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>

int main(int argc, char** argv) {
    catops::Options opt;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--1080")) { opt.width = 1920; opt.height = 1080; }
        else if (!std::strcmp(argv[i], "--fullscreen")) opt.fullscreen = true;
        else if (!std::strcmp(argv[i], "--validation")) opt.validation = true;
        else if (!std::strcmp(argv[i], "--demo")) opt.demo = true;
        else if (!std::strcmp(argv[i], "--bike")) opt.startOnBike = true;
        else if (!std::strcmp(argv[i], "--frames") && i + 1 < argc) opt.maxFrames = std::atol(argv[++i]);
        else if (!std::strcmp(argv[i], "--spawn") && i + 3 < argc) {   // dev: --spawn X Z YAW_DEGREES (0 = facing south)
            opt.customSpawn = true;
            opt.spawnX = float(std::atof(argv[++i]));
            opt.spawnZ = float(std::atof(argv[++i]));
            opt.spawnYawDeg = float(std::atof(argv[++i]));
        } else if (!std::strcmp(argv[i], "--particles") && i + 1 < argc) { opt.maxParticles = std::atoi(argv[++i]);
        } else if (!std::strcmp(argv[i], "--time") && i + 1 < argc) {   // dev: start time of day, 0..1 (0 = midnight)
            opt.startTime = float(std::atof(argv[++i]));
        }
        else if (!std::strcmp(argv[i], "--help") || !std::strcmp(argv[i], "-h")) {
            std::printf("catops [--1080] [--fullscreen] [--validation] [--demo] [--frames N] [--spawn X Z YAW] [--time T] [--bike] [--particles N]\n");
            return 0;
        } else {
            std::fprintf(stderr, "unknown option: %s\n", argv[i]);
            return 1;
        }
    }
    if (std::getenv("CATOPS_VALIDATION")) opt.validation = true;
    try {
        catops::Game game;
        return game.run(opt);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "fatal: %s\n", e.what());
        return 1;
    }
}
