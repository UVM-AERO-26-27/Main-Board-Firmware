/**
 * @file state_machine.cpp
 * @brief Tractive system state machine logic
 */

#include "state_machine.h"

namespace {

/** @brief True when a board was heard from recently enough (REQ_SYS_003, REQ_SS0_001). */
bool IsFresh(uint32_t age_ms) { return age_ms <= kBoardTimeoutMs; }

}  // namespace

StateMachineOutputs StateMachine::Update(const StateMachineInputs& in) {
    // REQ_SS2_003 / REQ_SS3_004 (EV7.7): Falling edge of the start button triggers a state change. 
    const bool start_pressed_now = in.start_button && !start_was_pressed_;
    start_was_pressed_ = in.start_button;

    // TBD decision: opening the shutdown loop clears the precharge lockout.
    if (state_ == SystemState::kTractiveSystemOff && !in.loop_closed) {
        precharge_locked_out_ = false;
    }

    uint16_t faults = CheckFaults(in);
    const uint32_t time_in_state = in.now_ms - state_entry_ms_;

    switch (state_) {
        case SystemState::kTractiveSystemOff:
            // REQ_SS0_001, REQ_SS0_002: leave state 0 only when the following conditions are met
            if (faults == fault::kNone && in.loop_closed) {
                EnterState(SystemState::kPrecharge, in.now_ms);
            }
            break;

        case SystemState::kPrecharge:
            if (faults != fault::kNone) {
                EnterState(SystemState::kTractiveSystemOff, in.now_ms);  // REQ_SS1_005
            } else if (in.precharge_done && in.contactors_closed) {
                EnterState(SystemState::kReadyToDrive, in.now_ms);  // REQ_SS1_006
            } else if (time_in_state >= kPrechargeTimeoutMs) {
                // REQ_SS1_003, REQ_SS1_004: stop the request and return to state 0.
                precharge_locked_out_ = true;
                faults |= fault::kPrechargeTimeout;
                EnterState(SystemState::kTractiveSystemOff, in.now_ms);
            }
            break;

        case SystemState::kReadyToDrive:
            if (faults != fault::kNone) {
                EnterState(SystemState::kTractiveSystemOff, in.now_ms);  // REQ_SS2_005
            } else if (start_pressed_now) {
                EnterState(SystemState::kDrive, in.now_ms);  // REQ_SS2_003
            }
            break;

        case SystemState::kDrive:
            if (faults != fault::kNone) {
                EnterState(SystemState::kTractiveSystemOff, in.now_ms);  // REQ_SS3_006
            } else if (start_pressed_now) {
                EnterState(SystemState::kReadyToDrive, in.now_ms);  // REQ_SS3_004
            }
            break;
    }

    StateMachineOutputs out;
    out.state = state_;
    out.faults = faults;
    out.request_tractive_system = (state_ != SystemState::kTractiveSystemOff);

    // REQ_SS3_002: buzzer for kBuzzerDurationMs after entering state 3.
    // REQ_SS3_001: enable the inverter once the buzzer finishes.
    // REQ_SYS_004: inverter disabled (zero torque) in every other state.
    const uint32_t time_in_new_state = in.now_ms - state_entry_ms_;
    const bool driving = (state_ == SystemState::kDrive);
    out.buzzer_on = driving && time_in_new_state < kBuzzerDurationMs;
    out.inverter_enabled = driving && time_in_new_state >= kBuzzerDurationMs;
    return out;
}


void StateMachine::EnterState(SystemState next, uint32_t now_ms) {
    state_ = next;
    state_entry_ms_ = now_ms;
}