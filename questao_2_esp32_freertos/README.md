# Question 2 - Button Handling with ESP32 and FreeRTOS

![State diagram](../docs/assets/diagrama-estados.png)

## Solution

The input is sampled by a FreeRTOS task. The behavior is implemented as an ESP32-independent state machine so it can be unit-tested without hardware.

| State | Event | Action | Next state |
| --- | --- | --- | --- |
| \`OFF\` | Stable press after debounce | Store the start timestamp | \`ON\` |
| \`ON\` | Stable release after debounce | Calculate press duration | \`PROTECTED\` |
| \`PROTECTED\` | 10 seconds elapsed | Re-arm the input | \`OFF\` |

While in \`PROTECTED\`, button changes do not end the protection interval. If the button remains pressed when protection expires, it must stay stable for a new debounce interval before returning to \`ON\`.

## Design decisions

- \`esp_timer_get_time()\` provides a monotonic clock.
- The task uses \`vTaskDelay()\`, so no CPU time is wasted in a busy wait.
- Subtraction with \`uint32_t\` keeps elapsed-time calculations correct across wraparound.
- Debounce, GPIO, active level, pull mode, sample interval, and protection duration are configurable through \`menuconfig\`.
- The GPIO is periodically polled; for a button, this simplifies concurrency while still providing adequate latency.
- If the board already has an external pull resistor, select \`None\` to avoid changing the electrical network.

## Build with ESP-IDF

\`\`\`sh
idf.py set-target esp32
idf.py menuconfig
idf.py build
idf.py -p PORT flash monitor
\`\`\`

Options are available in the project-specific \`menuconfig\` section. \`app_main()\` configures the GPIO and creates the \`button_fsm\` task.

## Tests

\`test/test_button_fsm.c\` verifies contact bounce, event contents, press duration, the 10-second protection interval, a button held during protection, default configuration, input validation, and timer wraparound. Run the portable suite using the instructions in the root README.
