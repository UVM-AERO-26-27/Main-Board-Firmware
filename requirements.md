# Firmware Requirements Specification

## System Requirements
This represents the system wide functions that need to happen at any given state

* `REQ_SYS_001`: In every state, once CAN is running, the TSMCU shall send a heartbeat message every 100 ms (TBD) carrying the current state and a counter that goes up by one with each message.
* `REQ_SYS_002`: The firmware shall never clear or reset a battery management system (BMS) or insulation monitoring device fault. Only the manual reset button can do that (EV7.1).
* `REQ_SYS_003`: A fault is any of the following, and on any fault the TSMCU shall return to state 0 within 50 ms:
    * the BMS fault line is active (low)
    * the insulation monitoring device fault line is active (low)
    * the Vicor fault line is active (low), checked only in states 2 and 3 while the Vicor is running
    * Pac-Man, the BMS or the inverter has not been heard from within X ms (TBD)
    * in states 1 to 3, Pac-Man reports the shutdown loop open or the main contactors open
* `REQ_SYS_004`: Outside state 3, every command to the inverter shall be zero torque with the inverter disabled, so the motors spin freely.


## Boot Sequence
This section defines the behaviors which must happen at boot

* `REQ_BOOT_001`: As the first action of startup, the TSMCU shall set its outputs to their safe states: RTD_BUZZER, MAIN_CONTACT and PRECHARGE (the lamp check pin) LOW. VICOR_EN shall also be LOW, which leaves the Vicor on by default; this is intended, since the Vicor cannot run until the main contactors close. MAIN_CONTACT is unused (Pac-Man controls the main contactors) and stays LOW.
* `REQ_BOOT_002`: The TSMCU shall configure all other pins (except CAN TX/RX) from the pin table, with the start button input using the internal pull-down.
* `REQ_BOOT_003`: The MCU shall initialize the TWAI "Two wire automotive interface" (CAN) driver.
* `REQ_BOOT_004`: The CAN/TWAI driver shall be initialized with a fixed bit rate of 500 kbit/s.
* `REQ_BOOT_005`: If the TWAI controller driver fails to allocate or start, the system shall keep outputs safe, the car shall remain in State 0, and the fault is shown TBD.
* `REQ_BOOT_006`: The system state shall be initialized to kTractiveSystemOff (state 0).
* `REQ_BOOT_007`: The tasks shall be created from their functions for the program to run.
* `REQ_BOOT_008`: Within 1 second of power-up, the TSMCU shall drive the lamp check pin HIGH for 2.5 seconds (rules: 2–3 s, EV9.3), then LOW. The pin is labeled PRECHARGE on this board revision and will be renamed LAMP_CHECK on the next; its driver circuit is on the high voltage interface module. The lamp check shall not block the rest of startup.


## Task Definitions
This sections outlines the tasks to be created which will be used by the MCU in the main loop

* `REQ_TASK_001`: Control Task (highest priority, fixed rate, every 10 ms TBD): runs the state machine, works out torque, and sends the command to the inverter.
* `REQ_TASK_002`: CAN Receive Task (high priority): waits for incoming messages and stores the latest values from the BMS, the inverter and Pac-Man, and when each was last heard from.
* `REQ_TASK_003`: I/O Task (lower priority): reads the start button, pedals and brake pressure, and drives the buzzer, fans, pumps and lights.
* `REQ_TASK_004`: Supervisor Task (lowest priority): checks that every other task has checked in. The external watchdog chip is being removed on the next board revision, so what the supervisor does when a task stops checking in is TBD.


## System state 0
This section outlines the state 0 behaviors of the system state machine. **MCU checking and fault checking**

* `REQ_SS0_001`: State 0 shall consider startup conditions met when Pac-Man, the BMS and the inverter have each been heard from within X ms (TBD), no faults are active, and Pac-Man reports the shutdown loop closed.
* `REQ_SS0_002`: The system state shall not leave state 0 until startup conditions are met.

## System state 1
This section outlines the state 1 behaviors of the system state machine. **Precharge sequence control**

* `REQ_SS1_001`: State 1 shall not send a CAN message to Pac-Man unless no faults are active and all boards have been heard from.
* `REQ_SS1_002`: State 1 shall send a CAN command to Pac-Man to start the precharge sequence, and start a timer.
* `REQ_SS1_003`: If Pac-Man has not reported precharge done within 3.5 seconds (a named constant; the team may shorten it), state 1 shall stop the precharge request.
* `REQ_SS1_004`: Should the timer exceed the limit, state 1 shall return to state 0 immediately.
* `REQ_SS1_005`: On any fault, the state machine shall return to state 0, command zero torque and disable the inverter.
* `REQ_SS1_006`: When Pac-Man reports precharge done and the main contactors closed, the state machine shall move to state 2.


## System state 2
This section outlines the state 2 behaviors of the system state machine. **Process enabling inverter**

* `REQ_SS2_001`: The TSMCU shall not send a CAN command to enable the inverter until Pac-Man reports that precharge is done.
* `REQ_SS2_002`: VICOR_EN shall stay LOW (LOW = Vicor on). The Vicor starts by itself once the main contactors close.
* `REQ_SS2_003`: In state 2, a start button press shall move the system to state 3. The TSMCU shall act only on the moment the button is pressed (edge detection, EV7.7), so a held button does nothing more.
* `REQ_SS2_004`: Removed. The lamp check happens at power-up (REQ_BOOT_008).
* `REQ_SS2_005`: On any fault, the state machine shall return to state 0, command zero torque and disable the inverter.

## System state 3
This section outlines the state 3 behaviors of the system state machine. **Ready to drive**

* `REQ_SS3_001`: On entering state 3, the TSMCU shall send the CAN command to enable the inverter once the ready-to-drive buzzer finishes.
* `REQ_SS3_002`: On entering state 3, RTD_BUZZER shall be driven HIGH for 2 seconds (rules: 1–3 s, EV9.4), then LOW. The buzzer itself provides the 1000–3500 Hz tone at 80 dBA or more, and no similar sound shall be made at any other time.
* `REQ_SS3_003`: While the inverter is enabled, the TSMCU shall send a torque command from the pedals every control cycle, only when both pedal readings are within their valid ranges and agree within 15% of travel.
* `REQ_SS3_004`: In state 3, a start button press (edge detection) shall disable the inverter and return the system to state 2.
* `REQ_SS3_005`: If the two pedal readings disagree by more than 15% of travel, or either reading is outside its valid range (open circuit, short to ground or short to sensor power, EV3.5), the TSMCU shall command zero torque. Valid ranges are TBD from calibration.
* `REQ_SS3_006`: On any fault, the state machine shall return to state 0, command zero torque and disable the inverter.