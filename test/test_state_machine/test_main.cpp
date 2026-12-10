#include <unity.h>
#include "state_machine.h"

void setUp() {}
void tearDown() {}

// --- Helpers ---

/** @brief Inputs with every board heard recently, no faults, and the shutdown loop closed = Should allow precharge */
static StateMachineInputs AllGood(uint32_t now_ms) {
    StateMachineInputs in;
    in.now_ms = now_ms;
    in.pacman_age_ms = 10;
    in.bms_age_ms = 10;
    in.inverter_age_ms = 10;
    in.loop_closed = true;
    return in;
}

/** @brief AllGood, plus Pac-Man reporting precharge done and the main contactors closed. Helps states 2 and 3 function */
static StateMachineInputs Energized(uint32_t now_ms) {
    StateMachineInputs in = AllGood(now_ms);
    in.precharge_done = true;
    in.contactors_closed = true;
    return in;
}

/** @brief Drives a fresh state machine to state 2 (t = 0 to 100 ms). */
static void GoToReadyToDrive(StateMachine& sm) {
    sm.Update(AllGood(0)); // state 0 -> 1
    sm.Update(Energized(100)); // state 1 -> 2
}

/** @brief Drives a fresh state machine to state 3, entering it at t = 300 ms. */
static void GoToDrive(StateMachine& sm) {
    GoToReadyToDrive(sm);
    sm.Update(Energized(200)); // button released
    StateMachineInputs press = Energized(300);
    press.start_button = true;
    sm.Update(press); // state 2 -> 3
}

// --- Tests ---

void test_state_numbers_match_can_values() {
    // Uses static cast to convert enum values to their integer type for comparison
    TEST_ASSERT_EQUAL_UINT8(0, static_cast<uint8_t>(SystemState::kTractiveSystemOff));
    TEST_ASSERT_EQUAL_UINT8(1, static_cast<uint8_t>(SystemState::kPrecharge));
    TEST_ASSERT_EQUAL_UINT8(2, static_cast<uint8_t>(SystemState::kReadyToDrive));
    TEST_ASSERT_EQUAL_UINT8(3, static_cast<uint8_t>(SystemState::kDrive));
}