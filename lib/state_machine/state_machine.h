#ifndef STATE_MACHINE_H
#define STATE_MACHINE_H

/**
 * @file state_machine.h
 * @brief Tractive system startup sequence (rulebook EV7.8, Figure 41)
 */

#include <cstdint>

/**
 * @enum SystemState
 * @brief Represents the different states of the system.
 * 
 * The states include:
 * State = 0 - kTractiveSystemOff: The system is checking for faults and Ensuring responses from each board.
 * State = 1 - kPrecharge: The system is precharging and ensuring that the system is ready to drive. Timeout on precharge triggers state reset.
 * State = 2 - kReadyToDrive: The system closes main contactors. The system is ready to drive and waits for driver input. 
 * State = 3 - kDrive: The start button will enable the inverter. The system is in drive mode and the driver can control the vehicle. 
 */
enum class SystemState : uint8_t {
    kTractiveSystemOff = 0,
    kPrecharge = 1,
    kReadyToDrive = 2,
    kDrive = 3
};

// Timing constants which can be changed regardless of the logic they use.

/** @brief How long Pac-Man has to report precharge done (REQ_SS1_003). */
constexpr uint32_t kPrechargeTimeoutMs = 3500;

/** @brief How long the ready-to-drive buzzer sounds (REQ_SS3_002, rules allow 1-3 s, EV9.4). */
constexpr uint32_t kBuzzerDurationMs = 2000;

/** @brief How long a board can go unheard before it counts as a fault (REQ_SYS_003). TBD. */
constexpr uint32_t kBoardTimeoutMs = 500;

/** @brief Message age used for a board that has not been heard from since boot. */
constexpr uint32_t kNeverHeard = UINT32_MAX;

#endif // STATE_MACHINE_H
