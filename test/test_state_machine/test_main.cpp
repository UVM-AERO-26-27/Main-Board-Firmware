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

void test_REQ_BOOT_006_starts_in_state_0() {
    StateMachine sm;
    TEST_ASSERT_TRUE(sm.state() == SystemState::kTractiveSystemOff);
}

void test_REQ_SS0_001_stays_in_state_0_until_every_board_is_heard() {
    StateMachine sm;
    StateMachineInputs in = AllGood(0);
    in.inverter_age_ms = kNeverHeard;
    StateMachineOutputs out = sm.Update(in);
    TEST_ASSERT_TRUE(out.state == SystemState::kTractiveSystemOff);
    TEST_ASSERT_TRUE(out.faults & fault::kInverterTimeout);
}

void test_REQ_SS0_001_stays_in_state_0_while_loop_open() {
    StateMachine sm;
    StateMachineInputs in = AllGood(0);
    in.loop_closed = false;
    TEST_ASSERT_TRUE(sm.Update(in).state == SystemState::kTractiveSystemOff);
}

void test_REQ_SS0_002_stays_in_state_0_with_bms_fault() {
    StateMachine sm;
    StateMachineInputs in = AllGood(0);
    in.bms_fault = true;
    StateMachineOutputs out = sm.Update(in);
    TEST_ASSERT_TRUE(out.state == SystemState::kTractiveSystemOff);
    TEST_ASSERT_TRUE(out.faults & fault::kBms);
}

void test_REQ_SS0_001_moves_to_precharge_when_conditions_met() {
    StateMachine sm;
    StateMachineOutputs out = sm.Update(AllGood(0));
    TEST_ASSERT_TRUE(out.state == SystemState::kPrecharge);
    TEST_ASSERT_TRUE(out.request_tractive_system);
}

void test_REQ_SS1_006_precharge_done_moves_to_state_2() {
    StateMachine sm;
    sm.Update(AllGood(0));
    TEST_ASSERT_TRUE(sm.Update(Energized(100)).state == SystemState::kReadyToDrive);
}

void test_REQ_SS1_004_precharge_timeout_returns_to_state_0() {
    StateMachine sm;
    sm.Update(AllGood(0));  // enters precharge at t = 0
    TEST_ASSERT_TRUE(sm.Update(AllGood(kPrechargeTimeoutMs - 1)).state == SystemState::kPrecharge);
    StateMachineOutputs out = sm.Update(AllGood(kPrechargeTimeoutMs));
    TEST_ASSERT_TRUE(out.state == SystemState::kTractiveSystemOff);
    TEST_ASSERT_TRUE(out.faults & fault::kPrechargeTimeout);
    TEST_ASSERT_FALSE(out.request_tractive_system);
}

void test_precharge_retry_waits_for_loop_to_open_and_close() {
    StateMachine sm;
    sm.Update(AllGood(0));
    sm.Update(AllGood(kPrechargeTimeoutMs));  // times out
    TEST_ASSERT_TRUE(sm.Update(AllGood(4000)).state == SystemState::kTractiveSystemOff);
    StateMachineInputs open = AllGood(4100);
    open.loop_closed = false;
    sm.Update(open);  // loop opened: lockout cleared
    TEST_ASSERT_TRUE(sm.Update(AllGood(4200)).state == SystemState::kPrecharge);
}

void test_REQ_SS1_005_loop_opening_during_precharge_returns_to_state_0() {
    StateMachine sm;
    sm.Update(AllGood(0));
    StateMachineInputs in = AllGood(50);
    in.loop_closed = false;
    StateMachineOutputs out = sm.Update(in);
    TEST_ASSERT_TRUE(out.state == SystemState::kTractiveSystemOff);
    TEST_ASSERT_TRUE(out.faults & fault::kLoopOpen);
}

void test_REQ_SS2_003_start_press_moves_to_state_3() {
    StateMachine sm;
    GoToDrive(sm);
    TEST_ASSERT_TRUE(sm.state() == SystemState::kDrive);
}

void test_REQ_SS2_003_held_button_does_not_count_as_a_press() {
    StateMachine sm;
    // Button held from power-up through precharge.
    StateMachineInputs in = AllGood(0);
    in.start_button = true;
    sm.Update(in);
    StateMachineInputs energized = Energized(100);
    energized.start_button = true;
    sm.Update(energized);  // state 2, button still held
    energized.now_ms = 200;
    TEST_ASSERT_TRUE(sm.Update(energized).state == SystemState::kReadyToDrive);
}

void test_REQ_SS3_002_buzzer_sounds_for_2_s_then_REQ_SS3_001_inverter_enabled() {
    StateMachine sm;
    GoToDrive(sm);  // entered state 3 at t = 300
    StateMachineOutputs out = sm.Update(Energized(300 + kBuzzerDurationMs - 1));
    TEST_ASSERT_TRUE(out.buzzer_on);
    TEST_ASSERT_FALSE(out.inverter_enabled);
    out = sm.Update(Energized(300 + kBuzzerDurationMs));
    TEST_ASSERT_FALSE(out.buzzer_on);
    TEST_ASSERT_TRUE(out.inverter_enabled);
}

void test_REQ_SS3_004_start_press_returns_to_state_2() {
    StateMachine sm;
    GoToDrive(sm);
    sm.Update(Energized(400)); // button released
    StateMachineInputs press = Energized(500);
    press.start_button = true;
    StateMachineOutputs out = sm.Update(press);
    TEST_ASSERT_TRUE(out.state == SystemState::kReadyToDrive);
    TEST_ASSERT_FALSE(out.inverter_enabled);
}

void test_REQ_SS3_006_bms_fault_in_drive_returns_to_state_0() {
    StateMachine sm;
    GoToDrive(sm);
    StateMachineInputs in = Energized(3000);
    in.bms_fault = true;
    StateMachineOutputs out = sm.Update(in);
    TEST_ASSERT_TRUE(out.state == SystemState::kTractiveSystemOff);
    TEST_ASSERT_FALSE(out.inverter_enabled);
}

void test_REQ_SYS_003_insulation_fault_in_drive_returns_to_state_0() {
    StateMachine sm;
    GoToDrive(sm);
    StateMachineInputs in = Energized(3000);
    in.insulation_fault = true;
    TEST_ASSERT_TRUE(sm.Update(in).state == SystemState::kTractiveSystemOff);
}

void test_REQ_SYS_003_board_timeout_in_drive_returns_to_state_0() {
    StateMachine sm;
    GoToDrive(sm);
    StateMachineInputs in = Energized(3000);
    in.inverter_age_ms = kBoardTimeoutMs + 1;
    StateMachineOutputs out = sm.Update(in);
    TEST_ASSERT_TRUE(out.state == SystemState::kTractiveSystemOff);
    TEST_ASSERT_TRUE(out.faults & fault::kInverterTimeout);
}

void test_REQ_SYS_003_contactors_opening_in_state_2_returns_to_state_0() {
    StateMachine sm;
    GoToReadyToDrive(sm);
    StateMachineInputs in = Energized(200);
    in.contactors_closed = false;
    StateMachineOutputs out = sm.Update(in);
    TEST_ASSERT_TRUE(out.state == SystemState::kTractiveSystemOff);
    TEST_ASSERT_TRUE(out.faults & fault::kContactorsOpen);
}

void test_REQ_SYS_003_vicor_fault_ignored_before_state_2() {
    StateMachine sm;
    StateMachineInputs in = AllGood(0);
    in.vicor_fault = true;
    TEST_ASSERT_TRUE(sm.Update(in).state == SystemState::kPrecharge);
}

void test_REQ_SYS_003_vicor_fault_in_state_2_returns_to_state_0() {
    StateMachine sm;
    GoToReadyToDrive(sm);
    StateMachineInputs in = Energized(200);
    in.vicor_fault = true;
    StateMachineOutputs out = sm.Update(in);
    TEST_ASSERT_TRUE(out.state == SystemState::kTractiveSystemOff);
    TEST_ASSERT_TRUE(out.faults & fault::kVicor);
}

void test_REQ_SYS_004_inverter_disabled_outside_state_3() {
    StateMachine sm;
    TEST_ASSERT_FALSE(sm.Update(AllGood(0)).inverter_enabled); // state 1
    TEST_ASSERT_FALSE(sm.Update(Energized(100)).inverter_enabled); // state 2
    TEST_ASSERT_FALSE(sm.Update(Energized(5000)).buzzer_on); // still state 2
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_state_numbers_match_can_values);
    RUN_TEST(test_REQ_BOOT_006_starts_in_state_0);
    RUN_TEST(test_REQ_SS0_001_stays_in_state_0_until_every_board_is_heard);
    RUN_TEST(test_REQ_SS0_001_stays_in_state_0_while_loop_open);
    RUN_TEST(test_REQ_SS0_002_stays_in_state_0_with_bms_fault);
    RUN_TEST(test_REQ_SS0_001_moves_to_precharge_when_conditions_met);
    RUN_TEST(test_REQ_SS1_006_precharge_done_moves_to_state_2);
    RUN_TEST(test_REQ_SS1_004_precharge_timeout_returns_to_state_0);
    RUN_TEST(test_precharge_retry_waits_for_loop_to_open_and_close);
    RUN_TEST(test_REQ_SS1_005_loop_opening_during_precharge_returns_to_state_0);
    RUN_TEST(test_REQ_SS2_003_start_press_moves_to_state_3);
    RUN_TEST(test_REQ_SS2_003_held_button_does_not_count_as_a_press);
    RUN_TEST(test_REQ_SS3_002_buzzer_sounds_for_2_s_then_REQ_SS3_001_inverter_enabled);
    RUN_TEST(test_REQ_SS3_004_start_press_returns_to_state_2);
    RUN_TEST(test_REQ_SS3_006_bms_fault_in_drive_returns_to_state_0);
    RUN_TEST(test_REQ_SYS_003_insulation_fault_in_drive_returns_to_state_0);
    RUN_TEST(test_REQ_SYS_003_board_timeout_in_drive_returns_to_state_0);
    RUN_TEST(test_REQ_SYS_003_contactors_opening_in_state_2_returns_to_state_0);
    RUN_TEST(test_REQ_SYS_003_vicor_fault_ignored_before_state_2);
    RUN_TEST(test_REQ_SYS_003_vicor_fault_in_state_2_returns_to_state_0);
    RUN_TEST(test_REQ_SYS_004_inverter_disabled_outside_state_3);
    return UNITY_END();
}