# Question 3 - Gradual Power Control

## Proposed method

The requested setpoint and the applied power are kept as separate values. \`power_ramp_update()\` limits the change during each period; the ESP32 LEDC peripheral converts the resulting value, from 0 to 1000, into a PWM duty cycle. The FreeRTOS task only updates the peripheral compare value and never busy-waits.

For a DC resistive load, a MOSFET can switch the load. With a fixed voltage and PWM much faster than the thermal time constant, the average power is approximately:

\`P_average = duty * V² / R\`

The ESP32 output must control a properly sized gate driver and MOSFET. It must not drive the load directly.

## Hardware for a resistive load

- Size the MOSFET, driver, PCB traces, and thermal design for voltage, current, and surge conditions.
- Use a gate resistor and pull-down that keep the power stage off during reset and boot.
- Add a fuse and thermal protection; use current and temperature sensors when justified by risk.
- Keep the power return path separate from the microcontroller's sensitive return path.
- For mains AC, provide isolation, creepage and clearance distances, and certified components.

For AC heating, whole-cycle control synchronized to the zero crossing usually produces less EMI. Phase-angle control with a TRIAC or SCR responds faster but requires synchronization, compensation for the nonlinear relationship between firing angle and power, and additional filtering. The supplied firmware example uses PWM for a low-voltage DC load.

## If the load is inductive

The firmware ramp remains useful, but the resistive power stage must not be reused without additional protection. Inductance maintains current after switch-off and may create overvoltage.

- For unidirectional DC, add a flyback diode; a TVS, Zener, or clamp may accelerate demagnetization.
- Size the MOSFET, diode, and PCB traces for repetitive current and energy.
- In an H-bridge, prevent simultaneous conduction and enforce dead time.
- For AC, consider current phase shift, \`dv/dt\`, \`di/dt\`, TRIAC holding current, an RC snubber, and surge protection.
- Validate EMI, temperature, and waveforms on the actual hardware.

## ESP32/FreeRTOS firmware

\`app_main()\` configures the LEDC timer first and then the channel with zero duty, ensuring a safe startup. A 10-bit resolution was selected to support the complete configurable range from 100 Hz to 40 kHz on ESP32 while still providing approximately 0.1% per step. The task sets the configured target and applies a non-blocking ramp. Late calls are compensated by the number of elapsed periods, and rise and fall rates can be configured independently.

\`\`\`sh
idf.py set-target esp32
idf.py menuconfig
idf.py build
idf.py -p PORT flash monitor
\`\`\`

Options are available in the project-specific \`menuconfig\` section. Adjust the pin, frequency, target, and rates to match the hardware.

## Tests

\`test/test_power_ramp.c\` verifies rising and falling ramps, delayed calls, saturation, invalid inputs, and clock wraparound. The LEDC conversion and driver also require board-level integration tests with an oscilloscope and a safe load.
