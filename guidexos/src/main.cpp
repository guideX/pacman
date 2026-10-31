#include <guidexos/ui.h>

#include "bitmap_loader.h"
#include "game.h"
#include "game_types.h"
#include "pacman_event_batch.h"
#include "pacman_audio_runtime.h"
#include "pacman_timing.h"
#include "renderer.h"

#ifndef PACMAN_ENABLE_DIAGNOSTICS
#define PACMAN_ENABLE_DIAGNOSTICS 0
#endif

#ifndef PACMAN_ENABLE_PERFORMANCE_OVERLAY
#define PACMAN_ENABLE_PERFORMANCE_OVERLAY 0
#endif
#ifndef PACMAN_ENABLE_INPUT_DIAGNOSTIC_OVERLAY
#define PACMAN_ENABLE_INPUT_DIAGNOSTIC_OVERLAY 0
#endif

#ifndef PACMAN_HOSTED_DANGER_TEST
#define PACMAN_HOSTED_DANGER_TEST 0
#endif

#ifndef PACMAN_HOSTED_RED_MOVEMENT_TEST
#define PACMAN_HOSTED_RED_MOVEMENT_TEST 0
#endif

#ifndef PACMAN_HOSTED_PINK_MOVEMENT_TEST
#define PACMAN_HOSTED_PINK_MOVEMENT_TEST 0
#endif

#ifndef PACMAN_HOSTED_CYAN_MOVEMENT_TEST
#define PACMAN_HOSTED_CYAN_MOVEMENT_TEST 0
#endif

#ifndef PACMAN_HOSTED_ORANGE_MOVEMENT_TEST
#define PACMAN_HOSTED_ORANGE_MOVEMENT_TEST 0
#endif

#ifndef PACMAN_HOSTED_POWER_PILL_TEST
#define PACMAN_HOSTED_POWER_PILL_TEST 0
#endif
#ifndef PACMAN_HOSTED_LEVEL_TEST
#define PACMAN_HOSTED_LEVEL_TEST 0
#endif

#ifndef PACMAN_BAREMETAL_LEVEL_VALIDATION
#define PACMAN_BAREMETAL_LEVEL_VALIDATION 0
#endif
#ifndef PACMAN_HOSTED_FRUIT_TEST
#define PACMAN_HOSTED_FRUIT_TEST 0
#endif
#ifndef PACMAN_BAREMETAL_FRUIT_VALIDATION
#define PACMAN_BAREMETAL_FRUIT_VALIDATION 0
#endif

extern "C" void* memset(void* destination, int value, uint64_t bytes) {
    uint8_t* output = static_cast<uint8_t*>(destination);
    for (uint64_t i = 0; i < bytes; ++i) output[i] = static_cast<uint8_t>(value);
    return destination;
}

namespace {

static uint32_t g_levelPixels[kPacManWidth * kPacManMazeHeight];
static uint32_t g_spritePixels[256 * 352];
static uint32_t g_backgroundPixels[kPacManWidth * kPacManFrameHeight];
static uint32_t g_framePixels[kPacManWidth * kPacManFrameHeight];
static uint64_t g_frameSequence = 0;

#if PACMAN_ENABLE_INPUT_DIAGNOSTIC_OVERLAY
static uint32_t g_inputDiagnosticArrowEvents = 0;
static Direction g_inputDiagnosticLastDirection = Direction::None;
static bool g_inputDiagnosticLastKeyDown = false;
#endif

#if PACMAN_ENABLE_DIAGNOSTICS
static uint32_t g_pacbmTickMarkers = 0;
static uint32_t g_pacbmPollMarkers = 0;
static uint32_t g_pacbmUpdateMarkers = 0;
static uint32_t g_pacbmFrameMarkers = 0;
static uint64_t g_directionKeyDownEvents = 0;
static uint64_t g_directionKeyUpEvents = 0;
static uint64_t g_turnAcceptedEvents = 0;
static uint64_t g_blockedDirectionEvents = 0;
static uint64_t g_turnAcceptanceLatencyTotalMs = 0;
static uint64_t g_turnAcceptanceLatencyMaxMs = 0;
static uint64_t g_turnLatencyWindowTotalMs = 0;
static uint64_t g_turnLatencyWindowMaxMs = 0;
static uint64_t g_turnLatencyWindowCount = 0;
static uint64_t g_pendingTurnTickMs = 0;
static bool g_pendingTurnRequest = false;
static uint64_t g_actorLastProgressTicksMs[5] = {};
static int g_actorLastX[5] = {};
static int g_actorLastY[5] = {};
static uint64_t g_frameDurationSamples = 0;
static uint64_t g_frameDurationTotalMs = 0;
static uint64_t g_frameDurationBuckets[129] = {};
static uint64_t g_frameIntervalSamples = 0;
static uint64_t g_frameIntervalTotalMs = 0;
static uint64_t g_frameIntervalBuckets[513] = {};
static uint64_t g_lastFrameStartMs = 0;
static bool g_hasFrameStart = false;
static uint64_t g_composeSamples = 0;
static uint64_t g_composeTotalMs = 0;
static uint64_t g_composeBuckets[129] = {};
static uint64_t g_presentSamples = 0;
static uint64_t g_presentTotalMs = 0;
static uint64_t g_presentBuckets[129] = {};
static uint64_t g_updateSamples = 0;
static uint64_t g_updateTotalMs = 0;
static uint64_t g_updateBuckets[129] = {};
static uint64_t g_directionCallSamples = 0;
static uint64_t g_directionCallTotalMs = 0;
static uint64_t g_directionCallBuckets[129] = {};
static uint64_t g_pollEventSamples = 0;
static uint64_t g_pollEventTotalMs = 0;
static uint64_t g_pollEventMaxMs = 0;
static uint64_t g_pollEventBuckets[129] = {};
static uint64_t g_eventBatchSamples = 0;
static uint64_t g_eventBatchTotal = 0;
static uint64_t g_eventBatchMaximum = 0;
static uint64_t g_turnToPresentCount = 0;
static uint64_t g_turnToPresentTotalMs = 0;
static uint64_t g_turnToPresentMaxMs = 0;
static uint64_t g_turnToPresentStartMs = 0;
static bool g_turnToPresentPending = false;
static uint64_t g_lastHealthSampleMs = 0;
static uint64_t g_lastHealthFrameSequence = 0;
#if PACMAN_ENABLE_PERFORMANCE_OVERLAY
static uint64_t g_overlayWindowStartMs = 0;
static uint64_t g_overlayWindowStartFrame = 0;
static uint64_t g_overlayDirectionEvents = 0;
static uint32_t g_overlayFramesPerSecond = 0;
static uint32_t g_overlayInputEvents = 0;
static uint32_t g_overlayUpdateMs = 0;
static uint32_t g_overlayDrawMs = 0;
static uint32_t g_overlayPresentMs = 0;
#endif

static void pacbm_marker(gx_app_context* ctx, const char* marker) {
    if (!ctx || !ctx->host || !ctx->host->log || !marker) return;
    // Pass the read-only literal directly through the ABI.  Keeping the
    // breadcrumb out of a temporary application-stack buffer makes the
    // diagnostic path independent of the Native ELF stack boundary it is
    // measuring.
    ctx->host->log(ctx, marker);
}

static uint64_t pacbm_get_ticks_ms(gx_app_context* ctx) {
    const bool trace = g_pacbmTickMarkers < 10u;
    if (trace) pacbm_marker(ctx, "PACBM 12 GET_TICKS_BEGIN");
    const uint64_t value = gx_get_ticks_ms(ctx);
    if (trace) {
        pacbm_marker(ctx, "PACBM 13 GET_TICKS_END");
        ++g_pacbmTickMarkers;
    }
    return value;
}

static gx_result pacbm_poll_event(gx_app_context* ctx, gx_event* event, int timeoutMs) {
    const bool trace = g_pacbmPollMarkers < 5u;
    if (trace) pacbm_marker(ctx, "PACBM 14 POLL_EVENT_BEGIN");
    const uint64_t startMs = gx_get_ticks_ms(ctx);
    const gx_result result = ctx->host->poll_event(ctx, event, timeoutMs);
    const uint64_t durationMs = gx_get_ticks_ms(ctx) - startMs;
    const uint32_t bucket = durationMs >= 128u ? 128u : static_cast<uint32_t>(durationMs);
    ++g_pollEventSamples;
    g_pollEventTotalMs += durationMs;
    if (durationMs > g_pollEventMaxMs) g_pollEventMaxMs = durationMs;
    ++g_pollEventBuckets[bucket];
    if (trace) {
        pacbm_marker(ctx, "PACBM 15 POLL_EVENT_END");
        ++g_pacbmPollMarkers;
    }
    return result;
}
#else
static void pacbm_marker(gx_app_context*, const char*) { }
static uint64_t pacbm_get_ticks_ms(gx_app_context* ctx) { return gx_get_ticks_ms(ctx); }
static gx_result pacbm_poll_event(gx_app_context* ctx, gx_event* event, int timeoutMs) {
    return ctx->host->poll_event(ctx, event, timeoutMs);
}
#endif

#if PACMAN_ENABLE_DIAGNOSTICS
static void append_timing_text(char* output, uint32_t* index, uint32_t capacity,
                               const char* value) {
    if (!output || !index || !value) return;
    while (*value && *index + 1u < capacity) output[(*index)++] = *value++;
}

static void append_timing_number(char* output, uint32_t* index, uint32_t capacity,
                                 uint64_t value) {
    char digits[20];
    uint32_t length = 0;
    do {
        digits[length++] = static_cast<char>('0' + (value % 10u));
        value /= 10u;
    } while (value != 0u && length < sizeof(digits));
    while (length > 0u && *index + 1u < capacity) output[(*index)++] = digits[--length];
}

static void append_timing_signed_number(char* output, uint32_t* index, uint32_t capacity,
                                        int64_t value) {
    if (value < 0) {
        append_timing_text(output, index, capacity, "-");
        value = -(value + 1) + 1;
    }
    append_timing_number(output, index, capacity, static_cast<uint64_t>(value));
}

static const char* diagnostic_play_state_name(PlayState state) {
    switch (state) {
    case PlayState::InitialReady: return "InitialReady";
    case PlayState::Playing: return "Playing";
    case PlayState::Dying: return "Dying";
    case PlayState::ReadyAfterDeath: return "ReadyAfterDeath";
    case PlayState::LevelComplete: return "LevelComplete";
    case PlayState::GameOver: return "GameOver";
    }
    return "Unknown";
}

static uint32_t diagnostic_held_direction_mask(const HeldDirections& held) {
    return (held.up ? 1u : 0u) | (held.down ? 2u : 0u) |
        (held.left ? 4u : 0u) | (held.right ? 8u : 0u);
}

static void initialize_diagnostic_progress(const GameState& game, uint64_t nowMs) {
    g_actorLastX[0] = game.pacman.x;
    g_actorLastY[0] = game.pacman.y;
    g_actorLastProgressTicksMs[0] = nowMs;
    for (uint32_t index = 0; index < kPacManGhostCount; ++index) {
        g_actorLastX[index + 1u] = game.ghosts[index].x;
        g_actorLastY[index + 1u] = game.ghosts[index].y;
        g_actorLastProgressTicksMs[index + 1u] = nowMs;
    }
}

static void record_diagnostic_progress(const GameState& game, uint64_t nowMs) {
    if (game.pacman.x != g_actorLastX[0] || game.pacman.y != g_actorLastY[0]) {
        g_actorLastX[0] = game.pacman.x;
        g_actorLastY[0] = game.pacman.y;
        g_actorLastProgressTicksMs[0] = nowMs;
    }
    for (uint32_t index = 0; index < kPacManGhostCount; ++index) {
        const GhostState& ghost = game.ghosts[index];
        const uint32_t actor = index + 1u;
        if (ghost.x != g_actorLastX[actor] || ghost.y != g_actorLastY[actor]) {
            g_actorLastX[actor] = ghost.x;
            g_actorLastY[actor] = ghost.y;
            g_actorLastProgressTicksMs[actor] = nowMs;
        }
    }
}

static uint64_t diagnostic_frame_percentile_ms(uint32_t percentile) {
    if (g_frameDurationSamples == 0u) return 0u;
    const uint64_t rank = (g_frameDurationSamples * percentile + 99u) / 100u;
    uint64_t cumulative = 0;
    for (uint32_t bucket = 0; bucket < 129u; ++bucket) {
        cumulative += g_frameDurationBuckets[bucket];
        if (cumulative >= rank) return bucket;
    }
    return 128u;
}

static uint64_t diagnostic_frame_interval_percentile_ms(uint32_t percentile) {
    if (g_frameIntervalSamples == 0u) return 0u;
    const uint64_t rank = (g_frameIntervalSamples * percentile + 99u) / 100u;
    uint64_t cumulative = 0;
    for (uint32_t bucket = 0; bucket < 513u; ++bucket) {
        cumulative += g_frameIntervalBuckets[bucket];
        if (cumulative >= rank) return bucket;
    }
    return 512u;
}

static void record_diagnostic_frame_interval(uint64_t frameStartMs) {
    if (g_hasFrameStart) {
        const uint64_t intervalMs = frameStartMs - g_lastFrameStartMs;
        const uint32_t bucket = intervalMs >= 512u ? 512u : static_cast<uint32_t>(intervalMs);
        ++g_frameIntervalSamples;
        g_frameIntervalTotalMs += intervalMs;
        ++g_frameIntervalBuckets[bucket];
    }
    g_lastFrameStartMs = frameStartMs;
    g_hasFrameStart = true;
}

static void record_diagnostic_frame_duration(uint64_t startMs, uint64_t finishMs) {
    const uint64_t durationMs = finishMs - startMs;
    const uint32_t bucket = durationMs >= 128u ? 128u : static_cast<uint32_t>(durationMs);
    ++g_frameDurationSamples;
    g_frameDurationTotalMs += durationMs;
    ++g_frameDurationBuckets[bucket];
}

static void record_diagnostic_duration(uint64_t durationMs, uint64_t& samples,
                                       uint64_t& totalMs, uint64_t* buckets,
                                       uint32_t maximumBucket) {
    const uint32_t bucket = durationMs >= maximumBucket
        ? maximumBucket : static_cast<uint32_t>(durationMs);
    ++samples;
    totalMs += durationMs;
    ++buckets[bucket];
}

static uint64_t diagnostic_duration_percentile_ms(const uint64_t* buckets,
                                                 uint32_t maximumBucket,
                                                 uint64_t samples,
                                                 uint32_t percentile) {
    if (samples == 0u) return 0u;
    const uint64_t rank = (samples * percentile + 99u) / 100u;
    uint64_t cumulative = 0;
    for (uint32_t bucket = 0; bucket <= maximumBucket; ++bucket) {
        cumulative += buckets[bucket];
        if (cumulative >= rank) return bucket;
    }
    return maximumBucket;
}

static void log_stage_timing_sample(gx_app_context* ctx) {
    if (!ctx || !ctx->host || !ctx->host->log) return;
    char message[768];
    uint32_t index = 0;
    append_timing_text(message, &index, sizeof(message), "PacMan stage timing compose_avg_ms=");
    append_timing_number(message, &index, sizeof(message),
        g_composeSamples == 0u ? 0u : g_composeTotalMs / g_composeSamples);
    append_timing_text(message, &index, sizeof(message), " compose_p95_ms=");
    append_timing_number(message, &index, sizeof(message),
        diagnostic_duration_percentile_ms(g_composeBuckets, 128u, g_composeSamples, 95u));
    append_timing_text(message, &index, sizeof(message), " compose_p99_ms=");
    append_timing_number(message, &index, sizeof(message),
        diagnostic_duration_percentile_ms(g_composeBuckets, 128u, g_composeSamples, 99u));
    append_timing_text(message, &index, sizeof(message), " present_avg_ms=");
    append_timing_number(message, &index, sizeof(message),
        g_presentSamples == 0u ? 0u : g_presentTotalMs / g_presentSamples);
    append_timing_text(message, &index, sizeof(message), " present_p95_ms=");
    append_timing_number(message, &index, sizeof(message),
        diagnostic_duration_percentile_ms(g_presentBuckets, 128u, g_presentSamples, 95u));
    append_timing_text(message, &index, sizeof(message), " present_p99_ms=");
    append_timing_number(message, &index, sizeof(message),
        diagnostic_duration_percentile_ms(g_presentBuckets, 128u, g_presentSamples, 99u));
    append_timing_text(message, &index, sizeof(message), " update_avg_ms=");
    append_timing_number(message, &index, sizeof(message),
        g_updateSamples == 0u ? 0u : g_updateTotalMs / g_updateSamples);
    append_timing_text(message, &index, sizeof(message), " update_p95_ms=");
    append_timing_number(message, &index, sizeof(message),
        diagnostic_duration_percentile_ms(g_updateBuckets, 128u, g_updateSamples, 95u));
    append_timing_text(message, &index, sizeof(message), " update_p99_ms=");
    append_timing_number(message, &index, sizeof(message),
        diagnostic_duration_percentile_ms(g_updateBuckets, 128u, g_updateSamples, 99u));
    append_timing_text(message, &index, sizeof(message), " direction_call_avg_ms=");
    append_timing_number(message, &index, sizeof(message),
        g_directionCallSamples == 0u ? 0u : g_directionCallTotalMs / g_directionCallSamples);
    append_timing_text(message, &index, sizeof(message), " direction_call_p95_ms=");
    append_timing_number(message, &index, sizeof(message), diagnostic_duration_percentile_ms(
        g_directionCallBuckets, 128u, g_directionCallSamples, 95u));
    append_timing_text(message, &index, sizeof(message), " direction_call_p99_ms=");
    append_timing_number(message, &index, sizeof(message), diagnostic_duration_percentile_ms(
        g_directionCallBuckets, 128u, g_directionCallSamples, 99u));
    append_timing_text(message, &index, sizeof(message), " poll_event_avg_ms=");
    append_timing_number(message, &index, sizeof(message),
        g_pollEventSamples == 0u ? 0u : g_pollEventTotalMs / g_pollEventSamples);
    append_timing_text(message, &index, sizeof(message), " poll_event_p95_ms=");
    append_timing_number(message, &index, sizeof(message), diagnostic_duration_percentile_ms(
        g_pollEventBuckets, 128u, g_pollEventSamples, 95u));
    append_timing_text(message, &index, sizeof(message), " poll_event_max_ms=");
    append_timing_number(message, &index, sizeof(message), g_pollEventMaxMs);
    append_timing_text(message, &index, sizeof(message), " event_batches=");
    append_timing_number(message, &index, sizeof(message), g_eventBatchSamples);
    append_timing_text(message, &index, sizeof(message), " events_per_batch_avg=");
    append_timing_number(message, &index, sizeof(message), g_eventBatchSamples == 0u ? 0u :
        g_eventBatchTotal / g_eventBatchSamples);
    append_timing_text(message, &index, sizeof(message), " events_per_batch_max=");
    append_timing_number(message, &index, sizeof(message), g_eventBatchMaximum);
    append_timing_text(message, &index, sizeof(message), " turn_to_present_count=");
    append_timing_number(message, &index, sizeof(message), g_turnToPresentCount);
    append_timing_text(message, &index, sizeof(message), " turn_to_present_avg_ms=");
    append_timing_number(message, &index, sizeof(message), g_turnToPresentCount == 0u ? 0u :
        g_turnToPresentTotalMs / g_turnToPresentCount);
    append_timing_text(message, &index, sizeof(message), " turn_to_present_max_ms=");
    append_timing_number(message, &index, sizeof(message), g_turnToPresentMaxMs);
    message[index] = '\0';
    ctx->host->log(ctx, message);
}

static void log_timing_sample(gx_app_context* ctx, const GameState& game,
                              const PacManFixedStepClock& clock, uint64_t nowMs) {
    if (!ctx || !ctx->host || !ctx->host->log) return;
    // Keep the complete diagnostics line available as counters grow during a
    // long soak; a shorter buffer could cut off dropped-time fields.
    char message[1024];
    uint32_t index = 0;
    append_timing_text(message, &index, sizeof(message), "PacMan timing elapsed_ms=");
    append_timing_number(message, &index, sizeof(message), clock.totalElapsedMs);
    append_timing_text(message, &index, sizeof(message), " simulation_ms=");
    append_timing_number(message, &index, sizeof(message), clock.totalSteps * 10u);
    append_timing_text(message, &index, sizeof(message), " guest_ticks_ms=");
    append_timing_number(message, &index, sizeof(message), nowMs);
    append_timing_text(message, &index, sizeof(message), " frame_seq=");
    append_timing_number(message, &index, sizeof(message), g_frameSequence);
    append_timing_text(message, &index, sizeof(message), " fps_milli=");
    const uint64_t sampleElapsedMs = clock.totalElapsedMs - g_lastHealthSampleMs;
    const uint64_t sampleFrameCount = g_frameSequence - g_lastHealthFrameSequence;
    append_timing_number(message, &index, sizeof(message),
        sampleElapsedMs == 0u ? 0u : sampleFrameCount * 1000000u / sampleElapsedMs);
    append_timing_text(message, &index, sizeof(message), " frame_avg_us=");
    append_timing_number(message, &index, sizeof(message),
        g_frameDurationSamples == 0u ? 0u :
            g_frameDurationTotalMs * 1000u / g_frameDurationSamples);
    append_timing_text(message, &index, sizeof(message), " frame_p95_ms=");
    append_timing_number(message, &index, sizeof(message), diagnostic_frame_percentile_ms(95u));
    append_timing_text(message, &index, sizeof(message), " frame_p99_ms=");
    append_timing_number(message, &index, sizeof(message), diagnostic_frame_percentile_ms(99u));
    append_timing_text(message, &index, sizeof(message), " frame_samples=");
    append_timing_number(message, &index, sizeof(message), g_frameDurationSamples);
    append_timing_text(message, &index, sizeof(message), " frame_interval_avg_ms=");
    append_timing_number(message, &index, sizeof(message),
        g_frameIntervalSamples == 0u ? 0u : g_frameIntervalTotalMs / g_frameIntervalSamples);
    append_timing_text(message, &index, sizeof(message), " frame_interval_p95_ms=");
    append_timing_number(message, &index, sizeof(message), diagnostic_frame_interval_percentile_ms(95u));
    append_timing_text(message, &index, sizeof(message), " frame_interval_p99_ms=");
    append_timing_number(message, &index, sizeof(message), diagnostic_frame_interval_percentile_ms(99u));
    append_timing_text(message, &index, sizeof(message), " frame_interval_samples=");
    append_timing_number(message, &index, sizeof(message), g_frameIntervalSamples);
    append_timing_text(message, &index, sizeof(message), " pacman_state=");
    append_timing_text(message, &index, sizeof(message), diagnostic_play_state_name(game.playState));
    append_timing_text(message, &index, sizeof(message), " pacman=");
    append_timing_signed_number(message, &index, sizeof(message), game.pacman.x);
    append_timing_text(message, &index, sizeof(message), ",");
    append_timing_signed_number(message, &index, sizeof(message), game.pacman.y);
    append_timing_text(message, &index, sizeof(message), " dir=");
    append_timing_text(message, &index, sizeof(message), game_direction_name(game.pacman.direction));
    append_timing_text(message, &index, sizeof(message), " requested=");
    append_timing_text(message, &index, sizeof(message), game_direction_name(game.pacman.requestedDirection));
    append_timing_text(message, &index, sizeof(message), " held_mask=");
    append_timing_number(message, &index, sizeof(message), diagnostic_held_direction_mask(game.held));
    append_timing_text(message, &index, sizeof(message), " pacman_progress_age_ms=");
    append_timing_number(message, &index, sizeof(message), nowMs - g_actorLastProgressTicksMs[0]);
    append_timing_text(message, &index, sizeof(message), " key_down=");
    append_timing_number(message, &index, sizeof(message), g_directionKeyDownEvents);
    append_timing_text(message, &index, sizeof(message), " key_up=");
    append_timing_number(message, &index, sizeof(message), g_directionKeyUpEvents);
    append_timing_text(message, &index, sizeof(message), " turn_accepts=");
    append_timing_number(message, &index, sizeof(message), g_turnAcceptedEvents);
    append_timing_text(message, &index, sizeof(message), " turn_latency_avg_ms=");
    append_timing_number(message, &index, sizeof(message),
        g_turnAcceptedEvents == 0u ? 0u : g_turnAcceptanceLatencyTotalMs / g_turnAcceptedEvents);
    append_timing_text(message, &index, sizeof(message), " turn_latency_max_ms=");
    append_timing_number(message, &index, sizeof(message), g_turnAcceptanceLatencyMaxMs);
    append_timing_text(message, &index, sizeof(message), " turn_latency_window_count=");
    append_timing_number(message, &index, sizeof(message), g_turnLatencyWindowCount);
    append_timing_text(message, &index, sizeof(message), " turn_latency_window_avg_ms=");
    append_timing_number(message, &index, sizeof(message),
        g_turnLatencyWindowCount == 0u ? 0u : g_turnLatencyWindowTotalMs / g_turnLatencyWindowCount);
    append_timing_text(message, &index, sizeof(message), " turn_latency_window_max_ms=");
    append_timing_number(message, &index, sizeof(message), g_turnLatencyWindowMaxMs);
    append_timing_text(message, &index, sizeof(message), " blocked_turns=");
    append_timing_number(message, &index, sizeof(message), g_blockedDirectionEvents);
    append_timing_text(message, &index, sizeof(message), " sim_steps=");
    append_timing_number(message, &index, sizeof(message), clock.totalSteps);
    append_timing_text(message, &index, sizeof(message), " backlog_ms=");
    append_timing_number(message, &index, sizeof(message), clock.accumulatedMs);
    append_timing_text(message, &index, sizeof(message), " max_backlog_ms=");
    append_timing_number(message, &index, sizeof(message), clock.maximumBacklogMs);
    append_timing_text(message, &index, sizeof(message), " dropped_ms=");
    append_timing_number(message, &index, sizeof(message), clock.droppedMilliseconds);
    append_timing_text(message, &index, sizeof(message), " catchup_frames=");
    append_timing_number(message, &index, sizeof(message), clock.catchUpFrames);
    append_timing_text(message, &index, sizeof(message), " max_steps_per_frame=");
    append_timing_number(message, &index, sizeof(message), clock.maximumStepsPerFrame);
    append_timing_text(message, &index, sizeof(message), " level=");
    append_timing_number(message, &index, sizeof(message), game.levelNumber);
    message[index] = '\0';
    ctx->host->log(ctx, message);
    log_stage_timing_sample(ctx);
    g_lastHealthSampleMs = clock.totalElapsedMs;
    g_lastHealthFrameSequence = g_frameSequence;
    g_frameDurationSamples = 0;
    g_frameDurationTotalMs = 0;
    for (uint32_t bucket = 0; bucket < 129u; ++bucket) g_frameDurationBuckets[bucket] = 0;
    g_frameIntervalSamples = 0;
    g_frameIntervalTotalMs = 0;
    for (uint32_t bucket = 0; bucket < 513u; ++bucket) g_frameIntervalBuckets[bucket] = 0;
    g_turnLatencyWindowTotalMs = 0;
    g_turnLatencyWindowMaxMs = 0;
    g_turnLatencyWindowCount = 0;
    g_composeSamples = 0;
    g_composeTotalMs = 0;
    for (uint32_t bucket = 0; bucket < 129u; ++bucket) g_composeBuckets[bucket] = 0;
    g_presentSamples = 0;
    g_presentTotalMs = 0;
    for (uint32_t bucket = 0; bucket < 129u; ++bucket) g_presentBuckets[bucket] = 0;
    g_updateSamples = 0;
    g_updateTotalMs = 0;
    for (uint32_t bucket = 0; bucket < 129u; ++bucket) g_updateBuckets[bucket] = 0;
    g_directionCallSamples = 0;
    g_directionCallTotalMs = 0;
    for (uint32_t bucket = 0; bucket < 129u; ++bucket) g_directionCallBuckets[bucket] = 0;
    g_pollEventSamples = 0;
    g_pollEventTotalMs = 0;
    g_pollEventMaxMs = 0;
    for (uint32_t bucket = 0; bucket < 129u; ++bucket) g_pollEventBuckets[bucket] = 0;
    g_eventBatchSamples = 0;
    g_eventBatchTotal = 0;
    g_eventBatchMaximum = 0;
    g_turnToPresentCount = 0;
    g_turnToPresentTotalMs = 0;
    g_turnToPresentMaxMs = 0;
}
#endif

static const uint32_t kMaxCatchUpSteps = 8u;
static const uint64_t kVisualIntervalMs = 16u;
#if PACMAN_ENABLE_INPUT_DIAGNOSTIC_OVERLAY
static const uint64_t kInputDiagnosticRefreshMs = 250u;
#endif
static const int kPacManRestartKeyEnter = 13;
static const int kPacManRestartKeySpace = 32;

static void clear_event(gx_event* event) {
    if (!event) return;
    event->size = 0;
    event->type = GX_EVENT_NONE;
    event->window = 0;
    event->param1 = 0;
    event->param2 = 0;
    event->param3 = 0;
    event->param4 = 0;
}

static gx_result present(gx_app_context* ctx, gx_handle window) {
    return gx_present_frame(ctx, window, 0, 0, kPacManWidth, kPacManFrameHeight,
        kPacManWidth * 4u, GX_PIXEL_FORMAT_XRGB8888, g_framePixels,
        kPacManWidth * kPacManFrameHeight * 4u);
}

#if PACMAN_HOSTED_DANGER_TEST || PACMAN_HOSTED_FRUIT_TEST || PACMAN_BAREMETAL_LEVEL_VALIDATION || PACMAN_BAREMETAL_FRUIT_VALIDATION
static void append_frame_text(char* message, uint32_t* index, uint32_t capacity, const char* text) {
    if (!message || !index || !text) return;
    for (uint32_t i = 0; text[i] && *index + 1u < capacity; ++i) message[(*index)++] = text[i];
}

static void append_frame_number(char* message, uint32_t* index, uint32_t capacity, uint64_t value) {
    char digits[20];
    uint32_t length = 0;
    do {
        digits[length++] = static_cast<char>('0' + (value % 10u));
        value /= 10u;
    } while (value != 0 && length < sizeof(digits));
    while (length > 0 && *index + 1u < capacity) message[(*index)++] = digits[--length];
}

static void append_frame_signed_number(char* message, uint32_t* index, uint32_t capacity,
                                       int64_t value) {
    if (value < 0) {
        append_frame_text(message, index, capacity, "-");
        value = -(value + 1) + 1;
    }
    append_frame_number(message, index, capacity, static_cast<uint64_t>(value));
}

static void append_validation_ghost(char* message, uint32_t* index, uint32_t capacity,
                                    const char* label, const GhostState& ghost) {
    append_frame_text(message, index, capacity, label);
    append_frame_signed_number(message, index, capacity, ghost.x);
    append_frame_text(message, index, capacity, ",");
    append_frame_signed_number(message, index, capacity, ghost.y);
    append_frame_text(message, index, capacity, " dir=");
    append_frame_text(message, index, capacity, game_direction_name(ghost.direction));
    append_frame_text(message, index, capacity, " target=");
    append_frame_signed_number(message, index, capacity, ghost.targetX);
    append_frame_text(message, index, capacity, ",");
    append_frame_signed_number(message, index, capacity, ghost.targetY);
    append_frame_text(message, index, capacity, " release=");
    append_frame_text(message, index, capacity, ghost_release_state_name(ghost.releaseState));
    append_frame_text(message, index, capacity, " condition=");
    append_frame_text(message, index, capacity, ghost_condition_name(ghost.condition));
    append_frame_text(message, index, capacity, " pp=");
    append_frame_number(message, index, capacity, ghost.powerPillStepsRemaining);
    append_frame_text(message, index, capacity, " anim=");
    append_frame_number(message, index, capacity, ghost.animationFrame);
}

static const char* validation_state_name(PlayState state) {
    switch (state) {
    case PlayState::InitialReady: return "InitialReady";
    case PlayState::Playing: return "Playing";
    case PlayState::Dying: return "Dying";
    case PlayState::ReadyAfterDeath: return "Ready";
    case PlayState::LevelComplete: return "LevelComplete";
    case PlayState::GameOver: return "GameOver";
    }
    return "Unknown";
}

static void log_validation_frame(gx_app_context* ctx, gx_handle window, const GameState& game,
                                 uint64_t frameSequence, gx_result result) {
    if (!ctx || !ctx->host || !ctx->host->log) return;
    char message[1024];
    uint32_t index = 0;
    append_frame_text(message, &index, sizeof(message), "PacMan frame seq=");
    append_frame_number(message, &index, sizeof(message), frameSequence);
    append_frame_text(message, &index, sizeof(message), " window=");
    append_frame_number(message, &index, sizeof(message), window);
    append_frame_text(message, &index, sizeof(message), " state=");
    append_frame_text(message, &index, sizeof(message), validation_state_name(game.playState));
    append_frame_text(message, &index, sizeof(message), " step=");
    append_frame_number(message, &index, sizeof(message), game.simulationSteps);
    append_frame_text(message, &index, sizeof(message), " score=");
    append_frame_number(message, &index, sizeof(message), game.score);
    append_frame_text(message, &index, sizeof(message), " chain=");
    append_frame_number(message, &index, sizeof(message), game.ghostEatChain);
    append_frame_text(message, &index, sizeof(message), " lives=");
    append_frame_number(message, &index, sizeof(message), game.lives);
    append_frame_text(message, &index, sizeof(message), " level=");
    append_frame_number(message, &index, sizeof(message), game.levelNumber);
    append_frame_text(message, &index, sizeof(message), " pacman=");
    append_frame_number(message, &index, sizeof(message), static_cast<uint64_t>(game.pacman.x));
    append_frame_text(message, &index, sizeof(message), ",");
    append_frame_number(message, &index, sizeof(message), static_cast<uint64_t>(game.pacman.y));
    append_frame_text(message, &index, sizeof(message), " size=448x553 stride=1792 bytes=990976 result=");
    append_frame_number(message, &index, sizeof(message), static_cast<uint64_t>(static_cast<uint32_t>(result)));
    append_validation_ghost(message, &index, sizeof(message), " red=", game.ghosts[0]);
    append_validation_ghost(message, &index, sizeof(message), " pink=", game.ghosts[1]);
    append_validation_ghost(message, &index, sizeof(message), " cyan=", game.ghosts[2]);
    append_validation_ghost(message, &index, sizeof(message), " orange=", game.ghosts[3]);
    append_frame_text(message, &index, sizeof(message), " orangeDistanceTiles=");
    append_frame_number(message, &index, sizeof(message),
                        static_cast<uint64_t>(orange_distance_tiles(game.pacman, game.ghosts[3])));
    append_frame_text(message, &index, sizeof(message), " orangeTargetMode=");
    append_frame_text(message, &index, sizeof(message),
                      orange_uses_far_target(game.pacman, game.ghosts[3]) ? "far" : "near");
    const LevelRules rules = calculate_level_rules(game.levelNumber);
    const uint32_t speed = sanitize_game_speed(game.gameSpeed);
    append_frame_text(message, &index, sizeof(message), " pm=");
    append_frame_number(message, &index, sizeof(message), rules.pacmanMovePixelsPerStep * speed);
    append_frame_text(message, &index, sizeof(message), " ghost=");
    append_frame_number(message, &index, sizeof(message), rules.normalGhostMovePixelsPerStep * speed);
    append_frame_text(message, &index, sizeof(message), " fg=");
    append_frame_number(message, &index, sizeof(message), rules.frightenedGhostMoveIntervalSteps);
    append_frame_text(message, &index, sizeof(message), " pp=");
    append_frame_number(message, &index, sizeof(message), game_frightened_duration_steps(game));
    append_frame_text(message, &index, sizeof(message), " flash=");
    append_frame_number(message, &index, sizeof(message), game_frightened_flash_threshold(game));
    append_frame_text(message, &index, sizeof(message), " remaining=");
    append_frame_number(message, &index, sizeof(message), game.level.totalConsumablesRemaining);
    append_frame_text(message, &index, sizeof(message), " powerVisible=");
    append_frame_number(message, &index, sizeof(message), game.powerPillVisible ? 1u : 0u);
    append_frame_text(message, &index, sizeof(message), " powerBlink=");
    append_frame_number(message, &index, sizeof(message), game.powerPillBlinkStepsRemaining);
    append_frame_text(message, &index, sizeof(message), " fruitPhase=");
    append_frame_text(message, &index, sizeof(message), fruit_phase_name(game.fruit.phase));
    append_frame_text(message, &index, sizeof(message), " fruitType=");
    append_frame_number(message, &index, sizeof(message), game.fruit.fruitType);
    append_frame_text(message, &index, sizeof(message), " fruitX=");
    append_frame_signed_number(message, &index, sizeof(message), game.fruit.x);
    append_frame_text(message, &index, sizeof(message), " fruitY=");
    append_frame_signed_number(message, &index, sizeof(message), game.fruit.y);
    append_frame_text(message, &index, sizeof(message), " fruitTimer=");
    append_frame_number(message, &index, sizeof(message), game.fruit.visibleStepsRemaining);
    append_frame_text(message, &index, sizeof(message), " fruitScoreValue=");
    append_frame_number(message, &index, sizeof(message), game.fruit.scoreValue);
    append_frame_text(message, &index, sizeof(message), " fruitPopupTimer=");
    append_frame_number(message, &index, sizeof(message), game.fruit.popupStepsRemaining);
    append_frame_text(message, &index, sizeof(message), " fruitTimeCount=");
    append_frame_number(message, &index, sizeof(message), game.fruit.timeCountSteps);
    append_frame_text(message, &index, sizeof(message), " fruitAppearance=");
    append_frame_number(message, &index, sizeof(message), game.fruit.appearancesTriggered);
    append_frame_text(message, &index, sizeof(message), " lifeAwardMask=");
    append_frame_number(message, &index, sizeof(message), game.lifeAward.thresholdsAwardedMask);
    append_frame_text(message, &index, sizeof(message), " lifeAwards=");
    append_frame_number(message, &index, sizeof(message), game.lifeAward.awardsGranted);
    append_frame_text(message, &index, sizeof(message), " nextLife=");
    append_frame_number(message, &index, sizeof(message), game.lifeAward.nextThreshold);
    append_frame_text(message, &index, sizeof(message), " high=");
    append_frame_number(message, &index, sizeof(message), game.highScore);
    message[index] = '\0';
    ctx->host->log(ctx, message);
}
#endif

static bool render_and_present(gx_app_context* ctx, gx_handle window, const PacImage& sprites,
                              const GameState& game) {
    const uint64_t frameSequence = ++g_frameSequence;
#if PACMAN_ENABLE_DIAGNOSTICS
    const uint64_t frameStartMs = gx_get_ticks_ms(ctx);
    record_diagnostic_frame_interval(frameStartMs);
    const bool traceFrame = g_pacbmFrameMarkers < 3u;
    if (traceFrame) pacbm_marker(ctx, "PACBM 18 NEXT_FRAME_BEGIN");
#endif
#if PACMAN_ENABLE_DIAGNOSTICS
    const uint64_t composeStartMs = gx_get_ticks_ms(ctx);
#endif
    const bool composed = render_game_scene(&sprites, &game, g_backgroundPixels, g_framePixels,
                                             kPacManWidth * kPacManFrameHeight, frameSequence);
#if PACMAN_ENABLE_DIAGNOSTICS
    const uint64_t composeFinishMs = gx_get_ticks_ms(ctx);
    record_diagnostic_duration(composeFinishMs - composeStartMs, g_composeSamples,
                               g_composeTotalMs, g_composeBuckets, 128u);
#if PACMAN_ENABLE_PERFORMANCE_OVERLAY
    g_overlayDrawMs = static_cast<uint32_t>(composeFinishMs - composeStartMs);
#endif
#endif
    if (!composed) return false;
#if PACMAN_ENABLE_PERFORMANCE_OVERLAY
    if (g_overlayWindowStartMs == 0u) {
        g_overlayWindowStartMs = frameStartMs;
        g_overlayWindowStartFrame = frameSequence;
    } else if (frameStartMs - g_overlayWindowStartMs >= 1000u) {
        const uint64_t elapsedMs = frameStartMs - g_overlayWindowStartMs;
        const uint64_t frameCount = frameSequence - g_overlayWindowStartFrame;
        g_overlayFramesPerSecond = elapsedMs == 0u ? 0u :
            static_cast<uint32_t>(frameCount * 1000u / elapsedMs);
        g_overlayInputEvents = static_cast<uint32_t>(g_overlayDirectionEvents);
        g_overlayDirectionEvents = 0u;
        g_overlayWindowStartMs = frameStartMs;
        g_overlayWindowStartFrame = frameSequence;
    }
    PacManPerformanceOverlay overlay{};
    overlay.framesPerSecond = g_overlayFramesPerSecond;
    overlay.updateMs = g_overlayUpdateMs;
    overlay.drawMs = g_overlayDrawMs;
    overlay.presentMs = g_overlayPresentMs;
    overlay.inputEvents = g_overlayInputEvents;
    overlay.requestedDirection = game.pacman.requestedDirection;
    render_performance_overlay(g_framePixels, &overlay);
#endif
#if PACMAN_ENABLE_INPUT_DIAGNOSTIC_OVERLAY
    PacManInputDiagnosticOverlay inputOverlay{};
    inputOverlay.receivedArrowEvents = g_inputDiagnosticArrowEvents;
    inputOverlay.lastKeyDirection = g_inputDiagnosticLastDirection;
    inputOverlay.lastKeyDown = g_inputDiagnosticLastKeyDown;
    inputOverlay.frameHeartbeat = static_cast<uint32_t>(frameSequence);
    inputOverlay.simulationHeartbeat = static_cast<uint32_t>(game.simulationSteps);
    inputOverlay.game = &game;
    render_input_diagnostic_overlay(g_framePixels, &inputOverlay);
#endif
#if PACMAN_ENABLE_DIAGNOSTICS
    if (frameSequence == 1u) pacbm_marker(ctx, "PACBM 08 FIRST_FRAME_COMPOSED");
    if (frameSequence == 1u) pacbm_marker(ctx, "PACBM 09 FIRST_FRAME_CALL_BEGIN");
    const uint64_t presentStartMs = gx_get_ticks_ms(ctx);
#endif
    const gx_result result = present(ctx, window);
#if PACMAN_ENABLE_DIAGNOSTICS
    const uint64_t presentFinishMs = gx_get_ticks_ms(ctx);
    record_diagnostic_duration(presentFinishMs - presentStartMs, g_presentSamples,
                               g_presentTotalMs, g_presentBuckets, 128u);
#if PACMAN_ENABLE_PERFORMANCE_OVERLAY
    g_overlayPresentMs = static_cast<uint32_t>(presentFinishMs - presentStartMs);
#endif
    if (result == GX_OK && g_turnToPresentPending) {
        const uint64_t turnToPresentMs = presentFinishMs - g_turnToPresentStartMs;
        ++g_turnToPresentCount;
        g_turnToPresentTotalMs += turnToPresentMs;
        if (turnToPresentMs > g_turnToPresentMaxMs) g_turnToPresentMaxMs = turnToPresentMs;
        g_turnToPresentPending = false;
    }
    if (frameSequence == 1u) pacbm_marker(ctx, "PACBM 10 FIRST_FRAME_CALL_END");
    record_diagnostic_frame_duration(frameStartMs, presentFinishMs);
    if (traceFrame) {
        pacbm_marker(ctx, "PACBM 19 NEXT_FRAME_END");
        ++g_pacbmFrameMarkers;
    }
#endif
#if PACMAN_HOSTED_DANGER_TEST || PACMAN_HOSTED_FRUIT_TEST || PACMAN_BAREMETAL_LEVEL_VALIDATION || PACMAN_BAREMETAL_FRUIT_VALIDATION
    log_validation_frame(ctx, window, game, frameSequence, result);
#endif
    return result == GX_OK;
}

static void log_direction_request(gx_app_context* ctx, Direction direction) {
#if PACMAN_ENABLE_DIAGNOSTICS && !PACMAN_ENABLE_INPUT_DIAGNOSTIC_OVERLAY
    if (!ctx || !ctx->host || !ctx->host->log) return;
    char message[64];
    const char* name = game_direction_name(direction);
    uint32_t index = 0;
    const char* prefix = "PacMan requested direction: ";
    while (prefix[index] && index + 1u < sizeof(message)) {
        message[index] = prefix[index];
        ++index;
    }
    for (uint32_t i = 0; name[i] && index + 1u < sizeof(message); ++i) message[index++] = name[i];
    message[index] = '\0';
    ctx->host->log(ctx, message);
#else
    (void)ctx;
    (void)direction;
#endif
}

#if PACMAN_ENABLE_DIAGNOSTICS
static void log_diagnostic_key_event(gx_app_context* ctx, Direction direction,
                                     bool pressed, uint64_t nowMs) {
    if (pressed) ++g_directionKeyDownEvents;
    else ++g_directionKeyUpEvents;
#if !PACMAN_ENABLE_INPUT_DIAGNOSTIC_OVERLAY
    if (!ctx || !ctx->host || !ctx->host->log) return;
    char message[160];
    uint32_t index = 0;
    append_timing_text(message, &index, sizeof(message), "PacMan key event seq=");
    append_timing_number(message, &index, sizeof(message),
                         g_directionKeyDownEvents + g_directionKeyUpEvents);
    append_timing_text(message, &index, sizeof(message), " action=");
    append_timing_text(message, &index, sizeof(message), pressed ? "down" : "up");
    append_timing_text(message, &index, sizeof(message), " direction=");
    append_timing_text(message, &index, sizeof(message), game_direction_name(direction));
    append_timing_text(message, &index, sizeof(message), " tick_ms=");
    append_timing_number(message, &index, sizeof(message), nowMs);
    message[index] = '\0';
    ctx->host->log(ctx, message);
#else
    (void)ctx;
    (void)direction;
    (void)nowMs;
#endif
}
#endif

static void log_game_value(gx_app_context* ctx, const char* prefix, uint32_t value) {
#if PACMAN_ENABLE_DIAGNOSTICS
    if (!ctx || !ctx->host || !ctx->host->log || !prefix) return;
    char message[96];
    uint32_t index = 0;
    while (prefix[index] && index + 1u < sizeof(message)) message[index++] = prefix[index];
    char digits[10];
    uint32_t length = 0;
    do {
        digits[length++] = static_cast<char>('0' + (value % 10u));
        value /= 10u;
    } while (value != 0 && length < sizeof(digits));
    while (length > 0 && index + 1u < sizeof(message)) message[index++] = digits[--length];
    message[index] = '\0';
    ctx->host->log(ctx, message);
#else
    (void)ctx;
    (void)prefix;
    (void)value;
#endif
}

#if PACMAN_ENABLE_DIAGNOSTICS
static void log_diagnostic_ghost_state(gx_app_context* ctx, const char* label,
                                       const GhostState& ghost, const GameState& game,
                                       uint64_t nowMs, uint32_t actorIndex) {
    if (!ctx || !ctx->host || !ctx->host->log || !label) return;
    char message[256];
    uint32_t index = 0;
    auto append_text = [&message, &index](const char* text) {
        if (!text) return;
        for (uint32_t i = 0; text[i] && index + 1u < sizeof(message); ++i) message[index++] = text[i];
    };
    auto append_number = [&message, &index](int64_t value) {
        char digits[20];
        uint32_t length = 0;
        bool negative = value < 0;
        uint64_t magnitude = negative ? static_cast<uint64_t>(-(value + 1)) + 1u : static_cast<uint64_t>(value);
        do {
            digits[length++] = static_cast<char>('0' + (magnitude % 10u));
            magnitude /= 10u;
        } while (magnitude != 0 && length < sizeof(digits));
        if (negative && index + 1u < sizeof(message)) message[index++] = '-';
        while (length > 0 && index + 1u < sizeof(message)) message[index++] = digits[--length];
    };
    append_text("PacMan ");
    append_text(label);
    append_text(" state x=");
    append_number(ghost.x);
    append_text(" y=");
    append_number(ghost.y);
    append_text(" dir=");
    append_text(game_direction_name(ghost.direction));
    append_text(" target=");
    append_number(ghost.targetX);
    append_text(",");
    append_number(ghost.targetY);
    append_text(" release=");
    append_text(ghost_release_state_name(ghost.releaseState));
    append_text(" condition=");
    append_text(ghost_condition_name(ghost.condition));
    append_text(" active=");
    append_number(ghost.active ? 1 : 0);
    append_text(" collision_active=");
    append_number(ghost.collisionActive ? 1 : 0);
    const bool movementExpected = game.playState == PlayState::Playing && ghost.active &&
        ghost.releaseState == GhostReleaseState::Normal &&
        ghost.condition != GhostCondition::Eaten && ghost.condition != GhostCondition::Returning;
    const uint64_t progressAgeMs = nowMs - g_actorLastProgressTicksMs[actorIndex + 1u];
    append_text(" movement_expected=");
    append_number(movementExpected ? 1 : 0);
    append_text(" progress_age_ms=");
    append_number(progressAgeMs);
    append_text(" possible_stall=");
    append_number(movementExpected && progressAgeMs >= 5000u ? 1 : 0);
    append_text(" pp=");
    append_number(ghost.powerPillStepsRemaining);
    append_text(" anim=");
    append_number(ghost.animationFrame);
    message[index] = '\0';
    ctx->host->log(ctx, message);
}
#endif

static void log_game_events(gx_app_context* ctx, GameState& game) {
#if PACMAN_ENABLE_DIAGNOSTICS
    if (!ctx || !ctx->host || !ctx->host->log) return;
    if (game.normalPillConsumed) ctx->host->log(ctx, "PacMan normal pill consumed");
    if (game.powerPillConsumed) ctx->host->log(ctx, "PacMan power pill consumed");
    if (game.fruitTriggerReached) ctx->host->log(ctx, "PacMan fruit trigger reached");
    if (game.fruitSpawned) {
        ctx->host->log(ctx, "PacMan fruit spawned");
        log_game_value(ctx, "PacMan fruit type: ", game.fruit.fruitType);
        log_game_value(ctx, "PacMan fruit score: ", game.fruit.scoreValue);
        log_game_value(ctx, "PacMan fruit timer initialized: ", game.fruit.visibleStepsRemaining);
    }
    if (game.fruitExpired) ctx->host->log(ctx, "PacMan fruit expired");
    if (game.fruitConsumed) ctx->host->log(ctx, "PacMan fruit consumed");
    if (game.fruitScoreAwarded) log_game_value(ctx, "PacMan fruit score awarded: ", game.fruitScoreAwardedValue);
    if (game.fruitReset) {
        if (game.sessionRestarted) ctx->host->log(ctx, "PacMan fruit reset on new game");
        else if (game.levelReset || game.levelCompleteEntered) ctx->host->log(ctx, "PacMan fruit reset on level transition");
        else ctx->host->log(ctx, "PacMan fruit reset");
    }
    if (game.extraLifeThresholdCrossed) ctx->host->log(ctx, "PacMan extra-life threshold crossed");
    if (game.extraLifeAwarded) log_game_value(ctx, "PacMan extra life awarded: ", game.extraLifeAwardsThisUpdate);
    if (game.extraLifeSuppressed) ctx->host->log(ctx, "PacMan extra life suppressed at maximum lives");
    if (game.powerPillEncounterReset) ctx->host->log(ctx, "PacMan power-pill encounter reset");
    if (game.scoreChanged) log_game_value(ctx, "PacMan score updated: ", game.score);
    if (game.highScoreChanged) log_game_value(ctx, "PacMan high score updated: ", game.highScore);
    if (game.normalPillConsumed || game.powerPillConsumed) {
        log_game_value(ctx, "PacMan remaining consumables: ", game.level.totalConsumablesRemaining);
    }
    if (game.countUnderflow) ctx->host->log(ctx, "PacMan consumable count underflow prevented");
    if (game.levelCompleteEntered) {
        ctx->host->log(ctx, "PacMan level complete");
        log_game_value(ctx, "PacMan old level: ", game.levelNumber);
        const LevelRules rules = calculate_level_rules(game.levelNumber);
        log_game_value(ctx, "PacMan level rules PM pixels: ", rules.pacmanMovePixelsPerStep * sanitize_game_speed(game.gameSpeed));
        log_game_value(ctx, "PacMan level rules ghost pixels: ", rules.normalGhostMovePixelsPerStep * sanitize_game_speed(game.gameSpeed));
        log_game_value(ctx, "PacMan level rules frightened interval: ", rules.frightenedGhostMoveIntervalSteps);
        log_game_value(ctx, "PacMan level rules frightened duration: ", game_frightened_duration_steps(game));
        log_game_value(ctx, "PacMan level rules flash threshold: ", game_frightened_flash_threshold(game));
    }
    if (game.levelReset) {
        log_game_value(ctx, "PacMan level reset: ", game.levelNumber);
        log_game_value(ctx, "PacMan remaining consumables: ", game.level.totalConsumablesRemaining);
        ctx->host->log(ctx, "PacMan fruit-history display updated");
    }
    if (game.readyEntered) ctx->host->log(ctx, "PacMan Ready entered");
    if (game.gameplayResumed) ctx->host->log(ctx, "PacMan gameplay resumed");
    if (game.collisionDetected) ctx->host->log(ctx, "PacMan ghost collision detected");
    if (game.deathEntered) ctx->host->log(ctx, "PacMan death state entered");
    if (game.lifeDecremented) log_game_value(ctx, "PacMan life decremented; lives remaining: ", game.lives);
    if (game.actorReset) ctx->host->log(ctx, "PacMan actors reset after death");
    if (game.gameOverEntered) ctx->host->log(ctx, "PacMan Game Over entered");
    if (game.sessionRestarted) ctx->host->log(ctx, "PacMan new-game reset complete");
    for (uint32_t ghostIndex = 0; ghostIndex < kPacManGhostCount; ++ghostIndex) {
        if (game.ghostTimerInitialized[ghostIndex]) {
            log_game_value(ctx, "PacMan frightened timer initialized: ",
                           game_frightened_duration_steps(game));
        }
        if (game.ghostReversalRequested[ghostIndex]) ctx->host->log(ctx, "PacMan ghost reversal requested");
        if (game.ghostReversalApplied[ghostIndex]) ctx->host->log(ctx, "PacMan ghost reversal applied");
        if (game.ghostEnteredFrightened[ghostIndex]) ctx->host->log(ctx, "PacMan ghost entered frightened");
        if (game.frightenedFlashingBegan[ghostIndex]) ctx->host->log(ctx, "PacMan frightened flashing began");
        if (game.ghostTimerExpired[ghostIndex]) ctx->host->log(ctx, "PacMan ghost timer expired");
        if (game.ghostEaten[ghostIndex]) ctx->host->log(ctx, "PacMan ghost eaten");
        if (game.ghostEatScoreAwarded[ghostIndex]) {
            log_game_value(ctx, "PacMan ghost-eating score awarded: ", game.ghostEatScore[ghostIndex]);
            log_game_value(ctx, "PacMan score-chain index: ", game.ghostEatChain);
        }
        if (game.ghostEnteredReturning[ghostIndex]) {
            ctx->host->log(ctx, "PacMan ghost entered returning/reset state");
        }
        if (game.ghostReturned[ghostIndex]) ctx->host->log(ctx, "PacMan ghost returned to normal play");
    }
    // Session restart is an edge-triggered diagnostic event. Consume it after
    // the frame's event log so it cannot flood hosted serial output while the
    // restarted session continues playing.
    game.sessionRestarted = false;
#else
    (void)ctx;
    (void)game;
#endif
}

#if PACMAN_HOSTED_FRUIT_TEST || PACMAN_BAREMETAL_FRUIT_VALIDATION
struct FruitValidationTrace {
    uint8_t stage;
    uint32_t visibleHoldSteps;
};

static FruitValidationTrace g_fruitValidationTrace = {0, 0};

static void fruit_validation_log(gx_app_context* ctx, const char* text) {
    if (ctx && ctx->host && ctx->host->log && text) ctx->host->log(ctx, text);
}

static void prepare_fruit_validation_state(GameState* game) {
    if (!game) return;
    game->pacman.x = 232;
    game->pacman.y = 280;
    game->pacman.direction = Direction::None;
    game->pacman.facingDirection = Direction::Right;
    game->pacman.requestedDirection = Direction::None;
    game->pacman.offset = 0;
    game->pacman.speed = 0;
    for (uint32_t index = 0; index < kPacManGhostCount; ++index) {
        game->ghosts[index].speed = 0;
        game->ghosts[index].collisionActive = false;
    }
    game->suppressGhostCollisionsForValidation = true;
    game->fruit.timeCountSteps = kPacManFruitTriggerTime /
        sanitize_game_speed(game->gameSpeed) - 1u;
    game->visualDirty = true;
}

static void prepare_fruit_expiration_validation_state(GameState* game) {
    if (!game) return;
    prepare_fruit_validation_state(game);
    game->pacman.x = 64;
    game->pacman.y = 264;
}

static bool fruit_validation_prepare(gx_app_context* ctx, GameState* game) {
    if (!game || game->playState != PlayState::Playing) return false;
    if (g_fruitValidationTrace.stage == 0u) {
        game->score = 9500u;
        game->lives = kPacManInitialLives;
        game->lifeAward.thresholdsAwardedMask = 0u;
        game->lifeAward.awardsGranted = 0u;
        game->lifeAward.nextThreshold = 10000u;
        prepare_fruit_validation_state(game);
        g_fruitValidationTrace.stage = 1u;
        fruit_validation_log(ctx, "FRUITVAL PREPARE_SPAWN level=1 score=9500");
        return true;
    }
    if (g_fruitValidationTrace.stage == 3u) {
        prepare_fruit_expiration_validation_state(game);
        g_fruitValidationTrace.stage = 4u;
        fruit_validation_log(ctx, "FRUITVAL PREPARE_LEVEL4_EXPIRATION");
        return true;
    }
    if (g_fruitValidationTrace.stage == 5u) {
        game->levelNumber = 4u;
        game_reset_level(game);
        g_fruitValidationTrace.stage = 6u;
        fruit_validation_log(ctx, "FRUITVAL RESET_TO_LEVEL5");
        return true;
    }
    if (g_fruitValidationTrace.stage == 6u) {
        prepare_fruit_expiration_validation_state(game);
        g_fruitValidationTrace.stage = 7u;
        fruit_validation_log(ctx, "FRUITVAL PREPARE_LEVEL5_EXPIRATION");
        return true;
    }
    if (g_fruitValidationTrace.stage == 8u) {
        game->levelNumber = 7u;
        game_reset_level(game);
        g_fruitValidationTrace.stage = 9u;
        fruit_validation_log(ctx, "FRUITVAL RESET_TO_LEVEL8");
        return true;
    }
    if (g_fruitValidationTrace.stage == 9u) {
        prepare_fruit_expiration_validation_state(game);
        g_fruitValidationTrace.stage = 10u;
        fruit_validation_log(ctx, "FRUITVAL PREPARE_LEVEL8_EXPIRATION");
        return true;
    }
    return false;
}

static void fruit_validation_observe(gx_app_context* ctx, GameState* game) {
    if (!game) return;
    if (g_fruitValidationTrace.stage == 1u && game->fruitSpawned) {
        // Keep the spawned fruit visible for at least one presented frame.
        // The source collision is resolved before the timer advances, so a
        // Pac-Man centered on the fruit would otherwise collect it before a
        // hosted compositor checkpoint can observe the visible sprite.
        game->pacman.x = 64;
        game->pacman.y = 264;
        game->pacman.direction = Direction::None;
        game->pacman.requestedDirection = Direction::None;
        g_fruitValidationTrace.stage = 2u;
        fruit_validation_log(ctx, "FRUITVAL SPAWN_OBSERVED");
    } else if (g_fruitValidationTrace.stage == 2u && game->fruit.phase == FruitPhase::Visible) {
        // Hold a source-driven visible fruit long enough for a hosted frame capture.
        if (++g_fruitValidationTrace.visibleHoldSteps >= 50u) {
            game->pacman.x = kPacManFruitCenterX;
            game->pacman.y = kPacManFruitCenterY;
            game->pacman.direction = Direction::None;
            game->pacman.requestedDirection = Direction::None;
            g_fruitValidationTrace.stage = 12u;
        }
    } else if (g_fruitValidationTrace.stage == 12u && game->fruitConsumed) {
        fruit_validation_log(ctx, "FRUITVAL COLLECTION_OBSERVED");
        if (game->fruit.phase == FruitPhase::ScorePopup &&
            game->fruit.scoreValue == game->fruitScoreAwardedValue &&
            game->fruit.popupStepsRemaining == kPacManFruitScorePopupDurationSteps) {
            fruit_validation_log(ctx, "FRUITVAL SCORE_POPUP_OBSERVED");
        }
        if (game->extraLifeAwarded && game->score == 10000u && game->lives == 4u &&
            game->lifeAward.awardsGranted == 1u) {
            fruit_validation_log(ctx, "FRUITVAL EXTRA_LIFE_OBSERVED");
        } else if (game->score == 10000u && game->lives == 3u) {
            fruit_validation_log(ctx, "FRUITVAL EXTRA_LIFE_STATE_SCORE_OK_LIVES_LOW");
        } else if (game->score == 9500u && game->lives == 3u) {
            fruit_validation_log(ctx, "FRUITVAL EXTRA_LIFE_STATE_SCORE_UNCHANGED");
        } else if (game->score == 500u && game->lives == 3u) {
            fruit_validation_log(ctx, "FRUITVAL EXTRA_LIFE_STATE_SCORE_FRUIT_ONLY");
        } else {
            fruit_validation_log(ctx, "FRUITVAL EXTRA_LIFE_STATE_FAIL");
        }
        g_fruitValidationTrace.stage = 13u;
    } else if (g_fruitValidationTrace.stage == 13u &&
               game->fruit.phase == FruitPhase::Inactive &&
               game->fruit.appearancesTriggered == 1u) {
        fruit_validation_log(ctx, "FRUITVAL SCORE_POPUP_EXPIRED");
        // Select Level 4 after the popup expires through the normal level-reset
        // function. This assignment is validation preparation only.
        game->levelNumber = 3u;
        game_reset_level(game);
        g_fruitValidationTrace.stage = 3u;
    } else if (g_fruitValidationTrace.stage == 4u && game->fruitExpired) {
        fruit_validation_log(ctx, "FRUITVAL LEVEL4_EXPIRATION_OBSERVED");
        g_fruitValidationTrace.stage = 5u;
    } else if (g_fruitValidationTrace.stage == 7u && game->fruitExpired) {
        fruit_validation_log(ctx, "FRUITVAL LEVEL5_EXPIRATION_OBSERVED");
        g_fruitValidationTrace.stage = 8u;
    } else if (g_fruitValidationTrace.stage == 10u && game->fruitExpired) {
        fruit_validation_log(ctx, "FRUITVAL LEVEL8_EXPIRATION_OBSERVED");
        g_fruitValidationTrace.stage = 11u;
    }
}
#endif

#if PACMAN_BAREMETAL_LEVEL_VALIDATION
struct BaremetalLevelTrace {
    bool initialized;
    bool finalConsumableObserved;
    uint32_t preparedLevel;
    uint32_t transitionOldLevel;
    uint32_t transitionNewLevel;
    uint32_t completeTickMarkers;
    uint32_t readyTickMarkers;
    uint32_t pillColumn;
    uint32_t pillRow;
    uint32_t pillScoreBefore;
    uint32_t pillCountBefore;
    PlayState previousState;
    uint32_t previousStateTimer;
};

static BaremetalLevelTrace g_baremetalLevelTrace = {
    false, false, 0, 1, 1, 0, 0, 2, 1, 0, 1, PlayState::Playing, 0
};
static char g_baremetalStateMessages[32][1600];
static uint32_t g_baremetalStateMessageIndex = 0;

static uint32_t baremetal_state_timer(const GameState& game) {
    switch (game.playState) {
    case PlayState::LevelComplete: return game.levelCompleteStepsRemaining;
    case PlayState::ReadyAfterDeath: return game.readyStepsRemaining;
    case PlayState::Dying: return game.deathStepsRemaining;
    default: return 0;
    }
}

static void baremetal_short_marker(gx_app_context* ctx, const char* marker,
                                   uint32_t oldLevel, uint32_t newLevel) {
    if (!ctx || !ctx->host || !ctx->host->log || !marker) return;
    char message[160];
    uint32_t index = 0;
    append_frame_text(message, &index, sizeof(message), "BMLVL ");
    append_frame_text(message, &index, sizeof(message), marker);
    append_frame_text(message, &index, sizeof(message), " old=");
    append_frame_number(message, &index, sizeof(message), oldLevel);
    append_frame_text(message, &index, sizeof(message), " new=");
    append_frame_number(message, &index, sizeof(message), newLevel);
    message[index] = '\0';
    ctx->host->log(ctx, message);
}

static void baremetal_level_trace(gx_app_context* ctx, gx_handle window, const GameState& game,
                                  const char* marker, uint64_t tick, uint64_t tickDelta,
                                  uint64_t accumulatorMs, uint32_t fixedSteps,
                                  uint32_t oldLevel, uint32_t newLevel) {
    if (!ctx || !ctx->host || !ctx->host->log || !marker) return;
    // Keep short duplicate breadcrumbs only for markers that precede or
    // follow a burst-prone transition boundary. The state-bearing line is
    // the sole emission for timer/reset markers so deterministic counts stay
    // one-per-transition.
    if ((marker[0] == '0' && (marker[1] == '1' || marker[1] == '5' || marker[1] == '6' || marker[1] == '7')) ||
        (marker[0] == '1' && marker[1] == '6')) {
        baremetal_short_marker(ctx, marker, oldLevel, newLevel);
    }
    // One compact line per breadcrumb is intentional.  The guideXOS bare-metal
    // serial path is synchronous and can lose adjacent messages during a
    // catch-up burst; this line retains the full transition state without
    // doubling the traffic with a separate short and long message.
    char* compact = g_baremetalStateMessages[g_baremetalStateMessageIndex % 32u];
    ++g_baremetalStateMessageIndex;
    const uint32_t capacity = 1600u;
    uint32_t compactIndex = 0;
    append_frame_text(compact, &compactIndex, capacity, "BMLVL ");
    if (marker[0] == '0' && marker[1] == '6') {
        append_frame_text(compact, &compactIndex, capacity, "STATE marker=");
    }
    append_frame_text(compact, &compactIndex, capacity, marker);
    append_frame_text(compact, &compactIndex, capacity, " old=");
    append_frame_number(compact, &compactIndex, capacity, oldLevel);
    append_frame_text(compact, &compactIndex, capacity, " new=");
    append_frame_number(compact, &compactIndex, capacity, newLevel);
    append_frame_text(compact, &compactIndex, capacity, " rt=");
    append_frame_number(compact, &compactIndex, capacity, 1u);
    append_frame_text(compact, &compactIndex, capacity, " w=");
    append_frame_number(compact, &compactIndex, capacity, window);
    append_frame_text(compact, &compactIndex, capacity, " step=");
    append_frame_number(compact, &compactIndex, capacity, game.simulationSteps);
    append_frame_text(compact, &compactIndex, capacity, " tick=");
    append_frame_number(compact, &compactIndex, capacity, tick);
    append_frame_text(compact, &compactIndex, capacity, " dt=");
    append_frame_number(compact, &compactIndex, capacity, tickDelta);
    append_frame_text(compact, &compactIndex, capacity, " fs=");
    append_frame_number(compact, &compactIndex, capacity, fixedSteps);
    append_frame_text(compact, &compactIndex, capacity, " acc=");
    append_frame_number(compact, &compactIndex, capacity, accumulatorMs);
    append_frame_text(compact, &compactIndex, capacity, " level=");
    append_frame_number(compact, &compactIndex, capacity, game.levelNumber);
    append_frame_text(compact, &compactIndex, capacity, " state=");
    append_frame_text(compact, &compactIndex, capacity, validation_state_name(game.playState));
    append_frame_text(compact, &compactIndex, capacity, " timer=");
    append_frame_number(compact, &compactIndex, capacity, baremetal_state_timer(game));
    append_frame_text(compact, &compactIndex, capacity, " score=");
    append_frame_number(compact, &compactIndex, capacity, game.score);
    append_frame_text(compact, &compactIndex, capacity, " lives=");
    append_frame_number(compact, &compactIndex, capacity, game.lives);
    append_frame_text(compact, &compactIndex, capacity, " normal=");
    append_frame_number(compact, &compactIndex, capacity, game.level.normalPillsRemaining);
    append_frame_text(compact, &compactIndex, capacity, " power=");
    append_frame_number(compact, &compactIndex, capacity, game.level.powerPillsRemaining);
    append_frame_text(compact, &compactIndex, capacity, " total=");
    append_frame_number(compact, &compactIndex, capacity, game.level.totalConsumablesRemaining);
    append_frame_text(compact, &compactIndex, capacity, " pacman=");
    append_frame_signed_number(compact, &compactIndex, capacity, game.pacman.x);
    append_frame_text(compact, &compactIndex, capacity, ",");
    append_frame_signed_number(compact, &compactIndex, capacity, game.pacman.y);
    append_frame_text(compact, &compactIndex, capacity, " dir=");
    append_frame_text(compact, &compactIndex, capacity, game_direction_name(game.pacman.direction));
    append_frame_text(compact, &compactIndex, capacity, " requested=");
    append_frame_text(compact, &compactIndex, capacity, game_direction_name(game.pacman.requestedDirection));
    append_frame_text(compact, &compactIndex, capacity, " focused=");
    append_frame_number(compact, &compactIndex, capacity, game.focused ? 1u : 0u);
    append_frame_text(compact, &compactIndex, capacity, " frame=");
    append_frame_number(compact, &compactIndex, capacity, g_frameSequence);
    const LevelRules compactRules = calculate_level_rules(game.levelNumber);
    const uint32_t compactSpeed = sanitize_game_speed(game.gameSpeed);
    append_frame_text(compact, &compactIndex, capacity, " PM=");
    append_frame_number(compact, &compactIndex, capacity, compactRules.pacmanMovePixelsPerStep * compactSpeed);
    append_frame_text(compact, &compactIndex, capacity, " G=");
    append_frame_number(compact, &compactIndex, capacity, compactRules.normalGhostMovePixelsPerStep * compactSpeed);
    append_frame_text(compact, &compactIndex, capacity, " FG=");
    append_frame_number(compact, &compactIndex, capacity, compactRules.frightenedGhostMoveIntervalSteps);
    append_frame_text(compact, &compactIndex, capacity, " PP=");
    append_frame_number(compact, &compactIndex, capacity, game_frightened_duration_steps(game));
    append_frame_text(compact, &compactIndex, capacity, " flash=");
    append_frame_number(compact, &compactIndex, capacity, game_frightened_flash_threshold(game));
    if (marker[0] == '0' && marker[1] == '1') {
        append_frame_text(compact, &compactIndex, capacity,
                          " order=input>consumable-lookahead>level-completion>pacman-movement>animation>ghosts>collision>timers>render-dirty");
    }
    compact[compactIndex] = '\0';
    ctx->host->log(ctx, compact);
}

static void baremetal_level_validation_ready(gx_app_context* ctx, gx_handle window,
                                              const GameState& game, uint64_t tick) {
    if (g_baremetalLevelTrace.initialized) return;
    g_baremetalLevelTrace.initialized = true;
    g_baremetalLevelTrace.transitionOldLevel = game.levelNumber;
    g_baremetalLevelTrace.transitionNewLevel = game.levelNumber;
    g_baremetalLevelTrace.previousState = game.playState;
    g_baremetalLevelTrace.previousStateTimer = baremetal_state_timer(game);
    baremetal_level_trace(ctx, window, game, "01 VALIDATION_READY", tick, 0, 0, 0,
                          game.levelNumber, game.levelNumber);
}

static void baremetal_level_prepare_final_consumable(gx_app_context* ctx, gx_handle window,
                                                      GameState* game, uint64_t tick,
                                                      uint64_t accumulatorMs) {
    if (!game || !g_baremetalLevelTrace.initialized || game->playState != PlayState::Playing ||
        game->levelNumber > 4u || g_baremetalLevelTrace.preparedLevel == game->levelNumber) return;

    for (int row = 0; row < kPacManMazeRows; ++row) {
        for (int column = 0; column < kPacManMazeColumns; ++column) {
            if (game->level.cells[row][column] == CellType::Pill ||
                game->level.cells[row][column] == CellType::PowerPill) {
                game->level.cells[row][column] = CellType::Empty;
            }
        }
    }
    // The maze cell (2,1) is the next legal cell to the right of the aligned
    // Pac-Man start (24,24).  game_update performs the real look-ahead,
    // level_consume call, scoring, and completion decision on the next step.
    game->level.cells[1][2] = CellType::Pill;
    game->level.normalPillsRemaining = 1;
    game->level.powerPillsRemaining = 0;
    game->level.totalConsumablesRemaining = 1;
    game->pacman.x = 24;
    game->pacman.y = 24;
    game->pacman.offset = 0;
    game->pacman.direction = Direction::Right;
    game->pacman.facingDirection = Direction::Right;
    game->pacman.requestedDirection = Direction::Right;
    game->pacman.speed = 1;
    game->suppressGhostCollisionsForValidation = true;
    game->visualDirty = true;

    g_baremetalLevelTrace.transitionOldLevel = game->levelNumber;
    g_baremetalLevelTrace.transitionNewLevel = game->levelNumber;
    g_baremetalLevelTrace.preparedLevel = game->levelNumber;
    g_baremetalLevelTrace.finalConsumableObserved = false;
    g_baremetalLevelTrace.completeTickMarkers = 0;
    g_baremetalLevelTrace.readyTickMarkers = 0;
    g_baremetalLevelTrace.pillScoreBefore = game->score;
    g_baremetalLevelTrace.pillCountBefore = game->level.totalConsumablesRemaining;
    // Repeat the startup breadcrumb at the bounded setup point because the
    // initial serial burst can precede the reader.
    baremetal_level_trace(ctx, window, *game, "01 VALIDATION_READY", tick, 0,
                          accumulatorMs, 0, game->levelNumber, game->levelNumber);
    baremetal_short_marker(ctx, "02 FINAL_CONSUMABLE_PRESENT", game->levelNumber, game->levelNumber);
    baremetal_short_marker(ctx, "03 PACMAN_APPROACH", game->levelNumber, game->levelNumber);
    baremetal_short_marker(ctx, "04 FINAL_CONSUMABLE_LOOKAHEAD", game->levelNumber, game->levelNumber);
}

static void baremetal_level_observe_update(gx_app_context* ctx, gx_handle window,
                                            const GameState& game, uint64_t tick,
                                            uint64_t tickDelta, uint64_t accumulatorMs,
                                            uint32_t fixedSteps) {
    if (!g_baremetalLevelTrace.initialized) return;
    const uint32_t oldLevel = g_baremetalLevelTrace.transitionOldLevel;
    const uint32_t pendingLevel = g_baremetalLevelTrace.transitionNewLevel;
    if ((game.normalPillConsumed || game.powerPillConsumed) &&
        !g_baremetalLevelTrace.finalConsumableObserved) {
        g_baremetalLevelTrace.finalConsumableObserved = true;
        baremetal_level_trace(ctx, window, game, "05 FINAL_CONSUMABLE_EATEN", tick, tickDelta,
                              accumulatorMs, fixedSteps, oldLevel, pendingLevel);
        if (game.level.totalConsumablesRemaining == 0u) {
            baremetal_level_trace(ctx, window, game, "06 REMAINING_ZERO", tick, tickDelta,
                                  accumulatorMs, fixedSteps, oldLevel, pendingLevel);
            // Repeat the short collision breadcrumb after the zero-count
            // state snapshot; this keeps the exact final-eaten marker visible
            // even if the preceding log burst is sampled by the serial path.
            baremetal_short_marker(ctx, "05 FINAL_CONSUMABLE_EATEN", oldLevel, pendingLevel);
        }
        if (game.playState == PlayState::LevelComplete) {
            baremetal_level_trace(ctx, window, game, "07 LEVEL_COMPLETE_ENTER", tick, tickDelta,
                                  accumulatorMs, fixedSteps, oldLevel, pendingLevel);
        }
    }
    if (g_baremetalLevelTrace.previousState == PlayState::LevelComplete &&
        game.playState == PlayState::LevelComplete &&
        game.levelCompleteStepsRemaining != g_baremetalLevelTrace.previousStateTimer &&
        (g_baremetalLevelTrace.completeTickMarkers < 3u || game.levelCompleteStepsRemaining <= 2u)) {
        ++g_baremetalLevelTrace.completeTickMarkers;
        baremetal_level_trace(ctx, window, game, "08 LEVEL_COMPLETE_TICK", tick, tickDelta,
                              accumulatorMs, fixedSteps, oldLevel, pendingLevel);
    }
    if (g_baremetalLevelTrace.previousState == PlayState::LevelComplete && game.levelReset) {
        const uint32_t newLevel = game.levelNumber;
        baremetal_level_trace(ctx, window, game, "09 LEVEL_COMPLETE_EXPIRE", tick, tickDelta,
                              accumulatorMs, fixedSteps, oldLevel, newLevel);
        baremetal_short_marker(ctx, "10 LEVEL_INCREMENT", oldLevel, newLevel);
        baremetal_short_marker(ctx, "11 RULES_CALCULATED", oldLevel, newLevel);
        baremetal_short_marker(ctx, "12 MAZE_RESET", oldLevel, newLevel);
        baremetal_short_marker(ctx, "13 ACTORS_RESET", oldLevel, newLevel);
        baremetal_short_marker(ctx, "14 READY_ENTER", oldLevel, newLevel);
        g_baremetalLevelTrace.transitionNewLevel = newLevel;
        g_baremetalLevelTrace.completeTickMarkers = 0;
        g_baremetalLevelTrace.readyTickMarkers = 0;
    }
    if (g_baremetalLevelTrace.previousState == PlayState::ReadyAfterDeath &&
        game.playState == PlayState::ReadyAfterDeath &&
        game.readyStepsRemaining != g_baremetalLevelTrace.previousStateTimer &&
        (g_baremetalLevelTrace.readyTickMarkers < 3u || game.readyStepsRemaining <= 2u)) {
        ++g_baremetalLevelTrace.readyTickMarkers;
        baremetal_level_trace(ctx, window, game, "15 READY_TICK", tick, tickDelta,
                              accumulatorMs, fixedSteps, oldLevel, pendingLevel);
    }
    if (game.gameplayResumed) {
        baremetal_level_trace(ctx, window, game, "16 PLAYING_ENTER", tick, tickDelta,
                              accumulatorMs, fixedSteps, oldLevel, game.levelNumber);
        baremetal_short_marker(ctx, game.levelNumber == 2u ? "17 LEVEL_2_CONFIRMED" :
                               "17 LEVEL_PLAYING_CONFIRMED", oldLevel, game.levelNumber);
        baremetal_short_marker(ctx, game.levelNumber == 2u ? "17 LEVEL_2_CONFIRMED" :
                               "17 LEVEL_PLAYING_CONFIRMED", oldLevel, game.levelNumber);
        g_baremetalLevelTrace.transitionOldLevel = game.levelNumber;
        g_baremetalLevelTrace.transitionNewLevel = game.levelNumber;
    }
    g_baremetalLevelTrace.previousState = game.playState;
    g_baremetalLevelTrace.previousStateTimer = baremetal_state_timer(game);
}
#endif

#if PACMAN_HOSTED_DANGER_TEST && !PACMAN_HOSTED_RED_MOVEMENT_TEST
static bool apply_hosted_danger_test_placement(GameState* game, uint32_t* placementCount) {
    if (!game || !placementCount || game->playState != PlayState::Playing || *placementCount >= 3u) return false;
    const uint32_t stepsBetweenPlacements = kPacManDeathDurationSteps +
        kPacManReadyAfterDeathSteps + 300u;
    // Standalone sessions now spend the source-supported 4.5 seconds in the
    // initial Ready phase. Keep the validation collision deterministic, but
    // leave a short Playing capture window after that phase completes.
    const uint32_t firstPlacementStep = kPacManInitialReadyDurationSteps + 100u;
    const uint32_t nextPlacementStep = firstPlacementStep + *placementCount * stepsBetweenPlacements;
    if (game->simulationSteps < nextPlacementStep) return false;
    game->ghosts[0].x = game->pacman.x;
    game->ghosts[0].y = game->pacman.y;
    game->ghosts[0].offset = 0;
    game->ghosts[0].speed = 0;
    game->ghosts[0].active = true;
    game->visualDirty = true;
    ++*placementCount;
    return true;
}
#endif

#if PACMAN_HOSTED_POWER_PILL_TEST
static void configure_hosted_power_pill_test(GameState* game) {
    if (!game) return;
    // Row 23, column 1 is the historical lower-left power pill. Pac-Man is
    // held one tile above it so the first fixed update consumes it.
    game->pacman.x = 24;
    game->pacman.y = 360;
    game->pacman.direction = Direction::Down;
    game->pacman.facingDirection = Direction::Down;
    game->pacman.requestedDirection = Direction::Down;
    game->pacman.offset = 0;
    game->pacman.speed = 0;
    const int positions[4][2] = {{160, 232}, {192, 232}, {224, 232}, {256, 232}};
    for (uint32_t index = 0; index < kPacManGhostCount; ++index) {
        GhostState& ghost = game->ghosts[index];
        ghost.x = positions[index][0];
        ghost.y = positions[index][1];
        ghost.offset = 1;
        ghost.direction = Direction::Right;
        ghost.requestedDirection = Direction::Right;
        ghost.condition = GhostCondition::Normal;
        ghost.releaseState = GhostReleaseState::Normal;
        ghost.powerPillStepsRemaining = 0;
        ghost.collisionActive = true;
        ghost.speed = 1;
        ghost.active = true;
    }
    game->suppressGhostCollisionsForValidation = true;
    game->visualDirty = true;
}

static void apply_hosted_power_pill_test_step(GameState* game, bool* activated,
                                               uint32_t* movementWarmupSteps,
                                               bool* expirationArmed) {
    if (!game || !activated || !movementWarmupSteps || !expirationArmed ||
        game->playState != PlayState::Playing) return;
    if (!*activated && *movementWarmupSteps < 120u) {
        // Validation-only hold: it gives the shared production phase time to
        // show visible, hidden, and visible-again states before the normal
        // source pill-consumption path is allowed to run.
        game->pacman.x = 24;
        game->pacman.y = 360;
        game->pacman.direction = Direction::None;
        game->pacman.facingDirection = Direction::Down;
        game->pacman.requestedDirection = Direction::None;
        game->pacman.offset = 0;
        game->pacman.speed = 0;
        ++*movementWarmupSteps;
        return;
    }
    if (!*activated && *movementWarmupSteps == 120u) {
        game->pacman.direction = Direction::Down;
        game->pacman.facingDirection = Direction::Down;
        game->pacman.requestedDirection = Direction::Down;
        game->pacman.offset = 0;
        game->pacman.speed = 0;
        ++*movementWarmupSteps;
        return;
    }
    if (!*activated && game->ghosts[0].condition == GhostCondition::Frightened) {
        *activated = true;
    }
    if (!*activated) return;

    // Keep the first eight updates as a short movement warm-up, then let the
    // source timer run naturally until it enters its flashing window. Holding
    // collisions suppressed through that window makes the hosted proof
    // independent of repaint timing while leaving production behavior untouched.
    if (*movementWarmupSteps < 750u) {
        for (uint32_t index = 0; index < kPacManGhostCount; ++index) game->ghosts[index].speed = 1;
        game->pacman.x = 24;
        game->pacman.y = 360;
        game->pacman.direction = Direction::None;
        game->pacman.facingDirection = Direction::None;
        game->pacman.requestedDirection = Direction::None;
        game->pacman.offset = 1;
        game->pacman.speed = 0;
        game->suppressGhostCollisionsForValidation = true;
        ++*movementWarmupSteps;
        return;
    }

    if (game->ghostEatChain < 4u) {
        const GhostState& target = game->ghosts[game->ghostEatChain];
        game->pacman.x = target.x;
        game->pacman.y = target.y;
        game->pacman.direction = Direction::None;
        game->pacman.facingDirection = Direction::None;
        game->pacman.requestedDirection = Direction::None;
        game->pacman.offset = 1;
        game->pacman.speed = 0;
        game->suppressGhostCollisionsForValidation = false;
        return;
    }

    if (!*expirationArmed) {
        GhostState& ghost = game->ghosts[0];
        ghost.condition = GhostCondition::Frightened;
        ghost.powerPillStepsRemaining = 30;
        ghost.frightenedDelayToggle = false;
        ghost.collisionActive = false;
        ghost.speed = 0;
        game->frightenedFlashPhase = 0;
        game->suppressGhostCollisionsForValidation = true;
        *expirationArmed = true;
    }
}
#endif

#if PACMAN_HOSTED_LEVEL_TEST
static void hosted_level_test_set_consumable(GameState* game, bool powerPill) {
    if (!game) return;
    for (int row = 0; row < kPacManMazeRows; ++row) {
        for (int column = 0; column < kPacManMazeColumns; ++column) {
            if (game->level.cells[row][column] == CellType::Pill ||
                game->level.cells[row][column] == CellType::PowerPill) {
                game->level.cells[row][column] = CellType::Empty;
            }
        }
    }
    if (powerPill) {
        game->level.cells[23][1] = CellType::PowerPill;
        game->level.normalPillsRemaining = 0;
        game->level.powerPillsRemaining = 1;
        game->pacman.x = 24;
        game->pacman.y = 360;
        game->pacman.direction = Direction::Down;
        game->pacman.facingDirection = Direction::Down;
        game->pacman.requestedDirection = Direction::Down;
    } else {
        game->level.cells[1][2] = CellType::Pill;
        game->level.normalPillsRemaining = 1;
        game->level.powerPillsRemaining = 0;
        game->pacman.x = 24;
        game->pacman.y = 24;
        game->pacman.direction = Direction::Right;
        game->pacman.facingDirection = Direction::Right;
        game->pacman.requestedDirection = Direction::Right;
    }
    game->level.totalConsumablesRemaining = 1;
    game->pacman.offset = 0;
    game->pacman.speed = 0;
    game->suppressGhostCollisionsForValidation = true;
    game->visualDirty = true;
}

static bool prepare_hosted_level_test(GameState* game) {
    static uint32_t preparedResetCount = 0xFFFFFFFFu;
    static uint32_t targetHoldSteps = 0;
    static bool targetArmed = false;
    static uint32_t laterDeathPreparations = 0;
    static uint32_t gameOverHoldSteps = 0;
    static bool restartRequested = false;
    if (!game) return false;
    if (game->playState == PlayState::GameOver && !restartRequested) {
        // The validation-only flow exercises restart through the same
        // session-reset function used by the production Enter/Space path.
        if (gameOverHoldSteps < 8u) {
            ++gameOverHoldSteps;
            return false;
        }
        restartRequested = game_restart_session(game);
        return restartRequested;
    }
    if (restartRequested || game->playState != PlayState::Playing) return false;
    // Two normal-pill completions prove 1 -> 2 -> 3.  The next completion is
    // a level-8 power-pill transition, exercising the historical short timer
    // without inventing a zero-duration level that Nexgen clamps away.
    if (game->level.totalConsumablesRemaining == 244u && game->levelResetCount <= 3u &&
        preparedResetCount != game->levelResetCount) {
        if (game->levelResetCount == 3u) game->levelNumber = kPacManHistoricalMaximumLevel;
        hosted_level_test_set_consumable(game, game->levelResetCount == 3u);
        game->pacman.direction = Direction::None;
        game->pacman.facingDirection = Direction::Right;
        game->pacman.requestedDirection = Direction::None;
        preparedResetCount = game->levelResetCount;
        targetHoldSteps = 0;
        targetArmed = true;
        return true;
    }
    if (game->level.totalConsumablesRemaining == 1u && targetArmed) {
        if (targetHoldSteps < 8u) {
            ++targetHoldSteps;
            return false;
        }
        const bool powerPill = preparedResetCount == 3u;
        game->pacman.direction = powerPill ? Direction::Down : Direction::Right;
        game->pacman.facingDirection = game->pacman.direction;
        game->pacman.requestedDirection = game->pacman.direction;
        game->pacman.speed = 0;
        targetArmed = false;
        return true;
    }
    if (game->levelNumber == kPacManHistoricalMaximumLevel && game->levelResetCount >= 4u &&
        game->level.totalConsumablesRemaining == 244u && laterDeathPreparations < 3u) {
        // Later-level death/Game Over coverage is validation-only. Put
        // Pac-Man on Red's current tile and let normal collision resolution
        // enter Dying; no production timing or collision path is changed.
        game->pacman.x = game->ghosts[0].x;
        game->pacman.y = game->ghosts[0].y;
        game->pacman.direction = Direction::None;
        game->pacman.facingDirection = Direction::None;
        game->pacman.requestedDirection = Direction::None;
        game->pacman.offset = 0;
        game->pacman.speed = 0;
        game->ghosts[0].condition = GhostCondition::Normal;
        game->ghosts[0].collisionActive = true;
        game->ghosts[0].active = true;
        game->ghosts[0].offset = 0;
        game->ghosts[0].speed = 0;
        game->suppressGhostCollisionsForValidation = false;
        ++laterDeathPreparations;
        return true;
    }
    return false;
}
#endif

}

extern "C" gx_result GX_CALL gx_main(gx_app_context* ctx) {
    if (!ctx || !ctx->host || !ctx->host->log || !ctx->host->request_window || !ctx->host->poll_event ||
        !ctx->host->get_ticks_ms) return GX_ERROR_INVALID_ARGUMENT;
    ctx->host->log(ctx, "Nexgen PacMan Native ELF starting");
#if PACMAN_BAREMETAL_LEVEL_VALIDATION
    ctx->host->log(ctx, "PACMAN_BAREMETAL_LEVEL_VALIDATION=ON");
#endif

    PacImage level{};
    PacImage sprites{};
    if (!load_gximg(ctx, "resources/level1.gximg", g_levelPixels, kPacManWidth * kPacManMazeHeight, &level)) {
        ctx->host->log(ctx, "PacMan resource load failed");
        return GX_ERROR_FAILED;
    }
    pacbm_marker(ctx, "PACBM 05 LEVEL_RESOURCE_LOADED");
    if (!load_gximg(ctx, "resources/pacpics.gximg", g_spritePixels, 256u * 352u, &sprites)) {
        ctx->host->log(ctx, "PacMan resource load failed");
        return GX_ERROR_FAILED;
    }
    pacbm_marker(ctx, "PACBM 06 SPRITE_RESOURCE_LOADED");
    ctx->host->log(ctx, "PacMan resources loaded");
    const uint32_t loadedAudioResources = pacman_audio_load_resources(ctx);
    if (loadedAudioResources == 6u) {
        ctx->host->log(ctx, "PacMan audio resources loaded");
    } else {
        ctx->host->log(ctx, "PacMan audio resources partial; unavailable cues stay silent");
    }
    if (!level.pixels) {
        ctx->host->log(ctx, "PacMan background invariant failed: level pixels null");
    } else if (level.width != kPacManWidth) {
        ctx->host->log(ctx, "PacMan background invariant failed: level width");
    } else if (level.height < kPacManMazeHeight) {
        ctx->host->log(ctx, "PacMan background invariant failed: level height");
    } else if (level.strideBytes < level.width * 4u) {
        ctx->host->log(ctx, "PacMan background invariant failed: level stride");
    }
    ctx->host->log(ctx, "PacMan background render begin");
    if (!build_background_frame(&level, g_backgroundPixels, kPacManWidth * kPacManFrameHeight)) {
        ctx->host->log(ctx, "PacMan background render failed");
        return GX_ERROR_FAILED;
    }
    ctx->host->log(ctx, "PacMan background render complete");

    ctx->host->log(ctx, "PacMan game initialization begin");
    GameState game;
    game_initialize(&game);
    game_begin_initial_ready(&game);
    PacManAudioState audioState{};
    pacman_audio_initialize(&audioState);
    pacman_audio_start_session(&audioState, pacman_audio_submit, ctx);
    ctx->host->log(ctx, "PacMan game initialization complete");
#if PACMAN_ENABLE_DIAGNOSTICS
    ctx->host->log(ctx, "PacMan initial session state: InitialReady");
#endif
#if PACMAN_ENABLE_DIAGNOSTICS
    ctx->host->log(ctx, "PacMan ghosts initialized: Red, Pink, Cyan, and Orange moving");
    for (uint32_t index = 0; index < kPacManGhostCount; ++index) {
        const GhostState& ghost = game.ghosts[index];
        ctx->host->log(ctx, ghost_kind_name(ghost.kind));
    }
#endif
#if PACMAN_HOSTED_DANGER_TEST
    ctx->host->log(ctx, "PacMan hosted danger test placement enabled");
#endif
#if PACMAN_HOSTED_RED_MOVEMENT_TEST
    game.pacman.x = 64;
    game.pacman.y = 264;
    game.pacman.direction = Direction::None;
    game.pacman.facingDirection = Direction::None;
    game.pacman.requestedDirection = Direction::None;
    game.pacman.offset = 0;
    game.pacman.speed = 0;
    game.ghosts[0].targetX = game.pacman.x;
    game.ghosts[0].targetY = game.pacman.y;
    game.suppressGhostCollisionsForValidation = true;
    game.visualDirty = true;
    ctx->host->log(ctx, "PacMan hosted Red movement validation enabled");
#endif
#if PACMAN_HOSTED_PINK_MOVEMENT_TEST
    // Validation-only stable target: Pac-Man remains still while Pink's
    // house route and projected target are observed. This code is absent from
    // the production ELF and has no input/cheat-key path.
    game.pacman.x = 64;
    game.pacman.y = 232;
    game.pacman.direction = Direction::Right;
    game.pacman.facingDirection = Direction::Right;
    game.pacman.requestedDirection = Direction::None;
    game.pacman.offset = 1;
    game.pacman.speed = 0;
    {
        const GhostTarget pinkTarget = calculate_pink_target(game, game.pacman);
        game.ghosts[1].targetX = pinkTarget.x;
        game.ghosts[1].targetY = pinkTarget.y;
    }
    game.suppressGhostCollisionsForValidation = true;
    game.visualDirty = true;
    ctx->host->log(ctx, "PacMan hosted Pink movement validation enabled");
#endif
#if PACMAN_HOSTED_CYAN_MOVEMENT_TEST
    // Validation-only stable Pac-Man position. Cyan's historical target is
    // still calculated by the production update path; unrelated collisions
    // are suppressed until the bounded moving-Cyan collision window below.
    game.pacman.x = 64;
    game.pacman.y = 232;
    game.pacman.direction = Direction::Right;
    game.pacman.facingDirection = Direction::Right;
    game.pacman.requestedDirection = Direction::None;
    game.pacman.offset = 1;
    game.pacman.speed = 0;
    game.suppressGhostCollisionsForValidation = true;
    game.visualDirty = true;
    ctx->host->log(ctx, "PacMan hosted Cyan movement validation enabled");
#endif
#if PACMAN_HOSTED_ORANGE_MOVEMENT_TEST
    // Validation-only target control. Orange's normal release, movement,
    // target selection, tunnel handling, collision, and reset code remain the
    // production path; this hook only holds Pac-Man still and later moves it
    // across Orange's historical threshold. It is absent from pacman.elf.
    game.pacman.x = 64;
    game.pacman.y = 232;
    game.pacman.direction = Direction::Right;
    game.pacman.facingDirection = Direction::Right;
    game.pacman.requestedDirection = Direction::None;
    game.pacman.offset = 1;
    game.pacman.speed = 0;
    game.suppressGhostCollisionsForValidation = true;
    game.visualDirty = true;
    ctx->host->log(ctx, "PacMan hosted Orange movement validation enabled");
#endif
#if PACMAN_HOSTED_POWER_PILL_TEST
    configure_hosted_power_pill_test(&game);
    ctx->host->log(ctx, "PacMan hosted power-pill validation enabled");
#endif
#if PACMAN_HOSTED_FRUIT_TEST
    ctx->host->log(ctx, "PacMan hosted fruit and extra-life validation enabled");
#endif
#if PACMAN_BAREMETAL_FRUIT_VALIDATION
    ctx->host->log(ctx, "PACMAN_BAREMETAL_FRUIT_VALIDATION=ON");
    ctx->host->log(ctx, "PacMan bare-metal fruit and extra-life validation enabled");
#endif

    gx_handle window = 0;
    gx_result windowResult = GX_ERROR_UNSUPPORTED;
    ctx->host->log(ctx, "PacMan window request begin");
    if (ctx->host->request_window_ex) {
        windowResult = ctx->host->request_window_ex(ctx, "Nexgen PacMan", 480, 640,
            GX_WINDOW_FLAG_FIXED_SIZE | GX_WINDOW_FLAG_CENTERED, &window);
    } else {
        windowResult = ctx->host->request_window(ctx, "Nexgen PacMan", 480, 640, &window);
    }
    if (windowResult != GX_OK) {
        ctx->host->log(ctx, "PacMan window creation failed");
        return windowResult;
    }
    pacbm_marker(ctx, "PACBM 07 WINDOW_CREATED");
    ctx->host->log(ctx, "PacMan initial frame render begin");
    if (!render_and_present(ctx, window, sprites, game)) {
        ctx->host->log(ctx, "PacMan frame presentation failed");
        return GX_ERROR_FAILED;
    }
    ctx->host->log(ctx, "PacMan initial frame render complete");
    game.visualDirty = false;
    ctx->host->log(ctx, "PacMan interactive frame presented");
#if PACMAN_BAREMETAL_LEVEL_VALIDATION
    baremetal_level_validation_ready(ctx, window, game, pacbm_get_ticks_ms(ctx));
#endif

    pacbm_marker(ctx, "PACBM 11 MAIN_LOOP_ENTER");
    uint64_t previousTicks = pacbm_get_ticks_ms(ctx);
    uint64_t lastPresentedTicks = previousTicks;
    PacManFixedStepClock timingClock{};
    pacman_fixed_step_clock_initialize(&timingClock, previousTicks);
#if PACMAN_ENABLE_DIAGNOSTICS
    initialize_diagnostic_progress(game, previousTicks);
    g_lastHealthFrameSequence = g_frameSequence;
#endif
    bool running = true;
#if PACMAN_ENABLE_DIAGNOSTICS
    bool simulationStartedLogged = false;
    uint64_t lastTimingSampleTicks = previousTicks;
#endif
#if PACMAN_HOSTED_DANGER_TEST && !PACMAN_HOSTED_RED_MOVEMENT_TEST
    uint32_t hostedDangerPlacementCount = 0;
#endif
#if PACMAN_HOSTED_ORANGE_MOVEMENT_TEST
    bool orangeThresholdSwitched = false;
    uint64_t orangeThresholdSwitchStep = 0;
#endif
#if PACMAN_HOSTED_POWER_PILL_TEST
    bool hostedPowerPillActivated = false;
    uint32_t hostedPowerPillMovementWarmupSteps = 0;
    bool hostedPowerPillExpirationArmed = false;
#endif

    while (running) {
        gx_event event;
        clear_event(&event);
        gx_result eventResult = pacbm_poll_event(ctx, &event, 10);
        bool skipSimulationForRestart = false;
        uint32_t eventBatchSize = 0u;
        if (eventResult == GX_OK) {
            eventBatchSize = pacman_drain_event_batch(ctx, &event, &eventResult,
                kPacManMaxEventsPerBatch,
                [](gx_app_context* pollContext, gx_event* nextEvent, int timeoutMs) {
                    return pacbm_poll_event(pollContext, nextEvent, timeoutMs);
                }, [&](const gx_event& queuedEvent) {
                    if (queuedEvent.window != window) return true;
                    if (gx_event_is_paint(&queuedEvent)) {
                        if (game.visualDirty) {
                            if (!render_and_present(ctx, window, sprites, game)) running = false;
                            game.visualDirty = false;
                            lastPresentedTicks = pacbm_get_ticks_ms(ctx);
                        }
                    } else if (gx_event_is_close(&queuedEvent)) {
                        ctx->host->log(ctx, "PacMan close event received");
                        running = false;
                    } else if (gx_event_is_escape_down(&queuedEvent)) {
                        ctx->host->log(ctx, "PacMan Escape pressed");
                        running = false;
                    } else if (queuedEvent.type == GX_EVENT_WINDOW_BLUR) {
                        game_focus_lost(&game);
                        ctx->host->log(ctx, "PacMan focus lost; directional state cleared");
#if PACMAN_BAREMETAL_LEVEL_VALIDATION
                        ctx->host->log(ctx, "BMLVL FOCUS_LOST input_cleared");
#endif
                    } else if (queuedEvent.type == GX_EVENT_WINDOW_FOCUS) {
                        game_focus_gained(&game);
                        ctx->host->log(ctx, "PacMan focus gained; waiting for new direction");
#if PACMAN_BAREMETAL_LEVEL_VALIDATION
                        ctx->host->log(ctx, "BMLVL FOCUS_GAINED");
#endif
                    } else if (queuedEvent.type == GX_EVENT_KEY) {
                        if (queuedEvent.param2 == GX_KEY_ACTION_DOWN &&
                            game.playState == PlayState::GameOver &&
                            (queuedEvent.param1 == kPacManRestartKeyEnter ||
                             queuedEvent.param1 == kPacManRestartKeySpace)) {
                            if (game_restart_session(&game)) {
                                pacman_audio_reset_for_new_session(&audioState);
                                pacman_audio_start_session(&audioState, pacman_audio_submit, ctx);
#if PACMAN_ENABLE_DIAGNOSTICS
                                ctx->host->log(ctx, "PacMan session restarted");
#endif
                            }
                            skipSimulationForRestart = true;
                            return false;
                        }
                        const Direction direction = game_direction_for_key(queuedEvent.param1);
                        if (direction != Direction::None) {
#if PACMAN_ENABLE_INPUT_DIAGNOSTIC_OVERLAY
                            if (queuedEvent.param2 == GX_KEY_ACTION_DOWN ||
                                queuedEvent.param2 == GX_KEY_ACTION_UP) {
                                if (g_inputDiagnosticArrowEvents != 0xFFFFFFFFu) {
                                    ++g_inputDiagnosticArrowEvents;
                                }
                                g_inputDiagnosticLastDirection = direction;
                                g_inputDiagnosticLastKeyDown =
                                    queuedEvent.param2 == GX_KEY_ACTION_DOWN;
                            }
#endif
                            if (queuedEvent.param2 == GX_KEY_ACTION_DOWN) {
#if PACMAN_ENABLE_DIAGNOSTICS
                                g_pendingTurnTickMs = pacbm_get_ticks_ms(ctx);
                                g_pendingTurnRequest = true;
                                log_diagnostic_key_event(ctx, direction, true, g_pendingTurnTickMs);
#if PACMAN_ENABLE_PERFORMANCE_OVERLAY
                                ++g_overlayDirectionEvents;
#endif
                                const uint64_t directionCallStartMs = gx_get_ticks_ms(ctx);
#endif
                                game_press_direction(&game, direction);
#if PACMAN_ENABLE_DIAGNOSTICS
                                record_diagnostic_duration(gx_get_ticks_ms(ctx) - directionCallStartMs,
                                    g_directionCallSamples, g_directionCallTotalMs,
                                    g_directionCallBuckets, 128u);
#endif
                                log_direction_request(ctx, direction);
                            } else if (queuedEvent.param2 == GX_KEY_ACTION_UP) {
#if PACMAN_ENABLE_DIAGNOSTICS
                                log_diagnostic_key_event(ctx, direction, false, pacbm_get_ticks_ms(ctx));
#if PACMAN_ENABLE_PERFORMANCE_OVERLAY
                                ++g_overlayDirectionEvents;
#endif
                                const uint64_t directionCallStartMs = gx_get_ticks_ms(ctx);
#endif
                                game_release_direction(&game, direction);
#if PACMAN_ENABLE_DIAGNOSTICS
                                record_diagnostic_duration(gx_get_ticks_ms(ctx) - directionCallStartMs,
                                    g_directionCallSamples, g_directionCallTotalMs,
                                    g_directionCallBuckets, 128u);
#endif
                            }
                        }
                    }
                    return running;
                });
#if PACMAN_ENABLE_DIAGNOSTICS
            ++g_eventBatchSamples;
            g_eventBatchTotal += eventBatchSize;
            if (eventBatchSize > g_eventBatchMaximum) g_eventBatchMaximum = eventBatchSize;
#endif
        }
        if (eventResult != GX_OK && eventResult != GX_ERROR_TIMEOUT) {
            ctx->host->log(ctx, "PacMan poll_event failed");
            running = false;
        }

        if (!running) break;
        if (skipSimulationForRestart) continue;

        const uint64_t currentTicks = pacbm_get_ticks_ms(ctx);
        const uint64_t elapsedMs = pacman_fixed_step_clock_sample(&timingClock, currentTicks);

        uint32_t updates = 0;
        while (pacman_fixed_step_clock_has_step(timingClock) && updates < kMaxCatchUpSteps) {
#if PACMAN_HOSTED_FRUIT_TEST || PACMAN_BAREMETAL_FRUIT_VALIDATION
            fruit_validation_prepare(ctx, &game);
#endif
#if PACMAN_HOSTED_DANGER_TEST && !PACMAN_HOSTED_RED_MOVEMENT_TEST
            if (apply_hosted_danger_test_placement(&game, &hostedDangerPlacementCount)) {
                log_game_value(ctx, "PacMan hosted danger overlap placed: ", hostedDangerPlacementCount);
            }
#endif
#if PACMAN_HOSTED_RED_MOVEMENT_TEST
            if (game.playState == PlayState::Playing && game.suppressGhostCollisionsForValidation) {
                game.pacman.x = 64;
                game.pacman.y = 264;
                game.pacman.direction = Direction::None;
                game.pacman.facingDirection = Direction::None;
                game.pacman.requestedDirection = Direction::None;
                game.pacman.offset = 0;
                game.pacman.speed = 0;
                game.ghosts[0].targetX = game.pacman.x;
                game.ghosts[0].targetY = game.pacman.y;
            }
            if (game.suppressGhostCollisionsForValidation && game.simulationSteps >= 140u &&
                game.ghosts[0].y == 232 &&
                (game.ghosts[0].x <= 32 || game.ghosts[0].x >= 416)) {
                int collisionTargetX = game.ghosts[0].x;
                int collisionTargetY = game.ghosts[0].y;
                if (game.ghosts[0].direction == Direction::Left) collisionTargetX -= 32;
                if (game.ghosts[0].direction == Direction::Right) collisionTargetX += 32;
                if (game.ghosts[0].direction == Direction::Up) collisionTargetY -= 32;
                if (game.ghosts[0].direction == Direction::Down) collisionTargetY += 32;
                if (collisionTargetX < 16) collisionTargetX += 416;
                if (collisionTargetX > 431) collisionTargetX -= 416;
                game.pacman.x = collisionTargetX;
                game.pacman.y = collisionTargetY;
                game.pacman.direction = Direction::None;
                game.pacman.facingDirection = Direction::None;
                game.pacman.requestedDirection = Direction::None;
                game.pacman.offset = 0;
                game.pacman.speed = 0;
                game.ghosts[0].targetX = collisionTargetX;
                game.ghosts[0].targetY = collisionTargetY;
                game.suppressGhostCollisionsForValidation = false;
                ctx->host->log(ctx, "PacMan hosted Red movement collision window enabled");
            }
#endif
#if PACMAN_HOSTED_PINK_MOVEMENT_TEST
            if (game.playState == PlayState::Playing && game.suppressGhostCollisionsForValidation &&
                game.ghosts[1].releaseState == GhostReleaseState::Normal &&
                game.simulationSteps >= 240u) {
                // Put Pac-Man on the moving Pink body for one deterministic
                // validation collision; normal production collision code does
                // the actual death transition on the following update.
                game.pacman.x = game.ghosts[1].x;
                game.pacman.y = game.ghosts[1].y;
                game.pacman.direction = Direction::None;
                game.pacman.facingDirection = Direction::None;
                game.pacman.requestedDirection = Direction::None;
                game.pacman.offset = 0;
                game.pacman.speed = 0;
                game.suppressGhostCollisionsForValidation = false;
                ctx->host->log(ctx, "PacMan hosted Pink movement collision window enabled");
            }
#endif
#if PACMAN_HOSTED_CYAN_MOVEMENT_TEST
            if (game.playState == PlayState::Playing && game.suppressGhostCollisionsForValidation &&
                game.ghosts[2].releaseState == GhostReleaseState::Normal &&
                game.simulationSteps >= 300u) {
                // Place Pac-Man on the moving Cyan body for one deterministic
                // validation collision. Production has no placement hook.
                game.pacman.x = game.ghosts[2].x;
                game.pacman.y = game.ghosts[2].y;
                game.pacman.direction = Direction::None;
                game.pacman.facingDirection = Direction::None;
                game.pacman.requestedDirection = Direction::None;
                game.pacman.offset = 0;
                game.pacman.speed = 0;
                game.suppressGhostCollisionsForValidation = false;
                ctx->host->log(ctx, "PacMan hosted Cyan movement collision window enabled");
            }
#endif
#if PACMAN_HOSTED_ORANGE_MOVEMENT_TEST
            if (game.playState == PlayState::Playing && game.suppressGhostCollisionsForValidation &&
                !orangeThresholdSwitched && game.ghosts[3].releaseState == GhostReleaseState::Normal &&
                game.ghosts[3].offset == 0 && game.simulationSteps >= 240u) {
                // Cross from the far side to exactly four historical tiles at
                // Orange's next legal decision point. Four is intentionally
                // the near side because VB6 projects only when distance > 4.
                game.pacman.x = game.ghosts[3].x + 64;
                game.pacman.y = game.ghosts[3].y;
                game.pacman.direction = Direction::Left;
                game.pacman.facingDirection = Direction::Left;
                game.pacman.requestedDirection = Direction::None;
                game.pacman.offset = 0;
                game.pacman.speed = 0;
                orangeThresholdSwitched = true;
                orangeThresholdSwitchStep = game.simulationSteps;
                ctx->host->log(ctx, "PacMan hosted Orange threshold switch to near target");
            }
            if (game.playState == PlayState::Playing && game.suppressGhostCollisionsForValidation &&
                orangeThresholdSwitched && game.ghosts[3].releaseState == GhostReleaseState::Normal &&
                game.simulationSteps >= orangeThresholdSwitchStep + 80u) {
                game.pacman.x = game.ghosts[3].x;
                game.pacman.y = game.ghosts[3].y;
                game.pacman.direction = Direction::None;
                game.pacman.facingDirection = Direction::None;
                game.pacman.requestedDirection = Direction::None;
                game.pacman.offset = 0;
                game.pacman.speed = 0;
                game.suppressGhostCollisionsForValidation = false;
                ctx->host->log(ctx, "PacMan hosted Orange movement collision window enabled");
            }
#endif
#if PACMAN_HOSTED_POWER_PILL_TEST
            apply_hosted_power_pill_test_step(&game, &hostedPowerPillActivated,
                                              &hostedPowerPillMovementWarmupSteps,
                                              &hostedPowerPillExpirationArmed);
#endif
#if PACMAN_HOSTED_LEVEL_TEST
            if (prepare_hosted_level_test(&game)) {
                ctx->host->log(ctx, "PacMan hosted level transition trigger prepared");
            }
#endif
#if PACMAN_BAREMETAL_LEVEL_VALIDATION
            baremetal_level_prepare_final_consumable(ctx, window, &game, currentTicks,
                                                      timingClock.accumulatedMs);
#endif
#if PACMAN_ENABLE_DIAGNOSTICS
            const bool traceUpdate = g_pacbmUpdateMarkers < 5u;
            if (traceUpdate) pacbm_marker(ctx, "PACBM 16 UPDATE_BEGIN");
            const uint64_t updateStartMs = gx_get_ticks_ms(ctx);
#endif
            game_update(&game);
#if PACMAN_ENABLE_DIAGNOSTICS
            const uint64_t updateFinishMs = gx_get_ticks_ms(ctx);
            record_diagnostic_duration(updateFinishMs - updateStartMs, g_updateSamples,
                                       g_updateTotalMs, g_updateBuckets, 128u);
#if PACMAN_ENABLE_PERFORMANCE_OVERLAY
            g_overlayUpdateMs = static_cast<uint32_t>(updateFinishMs - updateStartMs);
#endif
            record_diagnostic_progress(game, currentTicks);
#endif
            pacman_audio_process_game_events(&audioState, &game, pacman_audio_submit, ctx);
#if PACMAN_ENABLE_DIAGNOSTICS
            if (traceUpdate) {
                pacbm_marker(ctx, "PACBM 17 UPDATE_END");
                ++g_pacbmUpdateMarkers;
            }
#endif
            pacman_fixed_step_clock_consume_step(&timingClock);
            ++updates;
#if PACMAN_ENABLE_DIAGNOSTICS
            if (!simulationStartedLogged) {
                ctx->host->log(ctx, "PacMan fixed-step simulation started");
                simulationStartedLogged = true;
            }
            if (game.turnAccepted) {
                ++g_turnAcceptedEvents;
                g_turnToPresentStartMs = updateFinishMs;
                g_turnToPresentPending = true;
                if (g_pendingTurnRequest) {
                    const uint64_t latencyMs = currentTicks - g_pendingTurnTickMs;
                    g_turnAcceptanceLatencyTotalMs += latencyMs;
                    g_turnLatencyWindowTotalMs += latencyMs;
                    ++g_turnLatencyWindowCount;
                    if (latencyMs > g_turnAcceptanceLatencyMaxMs) {
                        g_turnAcceptanceLatencyMaxMs = latencyMs;
                    }
                    if (latencyMs > g_turnLatencyWindowMaxMs) {
                        g_turnLatencyWindowMaxMs = latencyMs;
                    }
                    g_pendingTurnRequest = false;
                }
#if !PACMAN_ENABLE_INPUT_DIAGNOSTIC_OVERLAY
                ctx->host->log(ctx, "PacMan buffered turn accepted");
#endif
            }
            if (game.becameBlocked) {
                ++g_blockedDirectionEvents;
#if !PACMAN_ENABLE_INPUT_DIAGNOSTIC_OVERLAY
                ctx->host->log(ctx, "PacMan direction blocked by maze wall");
#endif
            }
            if (game.tunnelWrapped) ctx->host->log(ctx, "PacMan tunnel wrap");
            if (game.redTunnelWrapped) ctx->host->log(ctx, "PacMan Red ghost tunnel wrap");
            if (game.cyanTunnelWrapped) ctx->host->log(ctx, "PacMan Cyan ghost tunnel wrap");
            if (game.orangeTunnelWrapped) ctx->host->log(ctx, "PacMan Orange ghost tunnel wrap");
#endif
#if PACMAN_BAREMETAL_LEVEL_VALIDATION
            baremetal_level_observe_update(ctx, window, game, currentTicks, elapsedMs,
                                            timingClock.accumulatedMs, updates);
#endif
#if PACMAN_HOSTED_FRUIT_TEST || PACMAN_BAREMETAL_FRUIT_VALIDATION
            fruit_validation_observe(ctx, &game);
#endif
            log_game_events(ctx, game);
        }
        pacman_fixed_step_clock_finish_frame(&timingClock, updates, kMaxCatchUpSteps);
#if PACMAN_ENABLE_DIAGNOSTICS
        if (currentTicks - lastTimingSampleTicks >= 60000u) {
            log_timing_sample(ctx, game, timingClock, currentTicks);
            // Actor positions and modes are sampled once per minute. Normal
            // update and render paths never emit repeated state snapshots.
            static const char* labels[] = {"Red", "Pink", "Cyan", "Orange"};
            for (uint32_t index = 0; index < kPacManGhostCount; ++index) {
                log_diagnostic_ghost_state(ctx, labels[index], game.ghosts[index], game,
                                           currentTicks, index);
            }
            lastTimingSampleTicks = currentTicks;
        }
#endif

#if PACMAN_ENABLE_INPUT_DIAGNOSTIC_OVERLAY
        const bool inputDiagnosticRefreshDue =
            currentTicks - lastPresentedTicks >= kInputDiagnosticRefreshMs;
#else
        const bool inputDiagnosticRefreshDue = false;
#endif
        if ((game.visualDirty || inputDiagnosticRefreshDue) &&
            currentTicks - lastPresentedTicks >= kVisualIntervalMs) {
            if (!render_and_present(ctx, window, sprites, game)) {
                ctx->host->log(ctx, "PacMan frame presentation failed");
                running = false;
            } else {
                game.visualDirty = false;
                lastPresentedTicks = currentTicks;
            }
        }
    }

    if (ctx->host->exit) {
        pacbm_marker(ctx, "PACBM 20 EXIT_REQUESTED");
        return ctx->host->exit(ctx, GX_OK);
    }
    return GX_OK;
}
