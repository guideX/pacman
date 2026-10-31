#pragma once

#include <guidexos/app.h>
#include "game_types.h"
#include "game_state.h"

struct PacManPerformanceOverlay {
    uint32_t framesPerSecond;
    uint32_t updateMs;
    uint32_t drawMs;
    uint32_t presentMs;
    uint32_t inputEvents;
    Direction requestedDirection;
};

struct PacManInputDiagnosticOverlay {
    uint32_t receivedArrowEvents;
    Direction lastKeyDirection;
    bool lastKeyDown;
    uint32_t frameHeartbeat;
    uint32_t simulationHeartbeat;
    const GameState* game;
};

bool build_background_frame(const PacImage* level, uint32_t* backgroundPixels, uint32_t framePixelCount);
bool render_game_scene(const PacImage* sprites, const GameState* game, const uint32_t* backgroundPixels,
                       uint32_t* framePixels, uint32_t framePixelCount, uint64_t validationFrameSequence = 0);
void render_performance_overlay(uint32_t* framePixels, const PacManPerformanceOverlay* overlay);
void render_input_diagnostic_overlay(uint32_t* framePixels,
                                     const PacManInputDiagnosticOverlay* overlay);
bool render_static_scene(const PacImage* level, const PacImage* sprites, uint32_t* framePixels, uint32_t framePixelCount);
