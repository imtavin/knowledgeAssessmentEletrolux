# Embedded Electronic Systems Technical Assessment

C solutions organized for technical review, independent execution, and publication in a repository. For questions that allow a framework, the integration uses **ESP-IDF and FreeRTOS**, while keeping domain logic separate from hardware so it can be tested on a host computer.

The original assessment is available in [`docs/Knowledge Assessment - C Programming Language - V06.pdf`](docs/Knowledge%20Assessment%20-%20C%20Programming%20Language%20-%20V06.pdf).
The written responses for Questions 4 and 6 are available in [`docs/Knowledge_Assessment_Responses_Gustavo_Espenchitt.docx`](docs/Knowledge_Assessment_Responses_Gustavo_Espenchitt.docx).

## Deliverables

| Question | Deliverable | Platform | Validation |
| --- | --- | --- | --- |
| [1 — `questao_1_c/`](questao_1_c/) | Statistics and a new even-number array | C17 | Unit tests + `main` |
| [2 — `questao_2_esp32_freertos/`](questao_2_esp32_freertos/) | Button, debounce, press duration, and protection | ESP32/FreeRTOS | FSM tests + `app_main` |
| [3 — `questao_3_esp32_freertos/`](questao_3_esp32_freertos/) | Power ramp and LEDC PWM | ESP32/FreeRTOS | Ramp tests + `app_main` |
| [4 — written response](docs/Knowledge_Assessment_Responses_Gustavo_Espenchitt.docx) | Circuit analysis and design document | Technical response in DOCX | Validation checklist |
| [5 — `questao_5_esp32_freertos/`](questao_5_esp32_freertos/) | UART/RS-485, CRC, parser, and ACK | ESP32/FreeRTOS | Protocol tests + `app_main` |
| [6 — written response](docs/Knowledge_Assessment_Responses_Gustavo_Espenchitt.docx) | Systematic HardFault diagnosis | Technical response in DOCX | Diagnostic checklist |

Questions 4 and 6 do not contain code because they are analysis questions; both answers are kept in the DOCX under `docs/`. For implementation questions, each folder contains its own entry point and a `test` directory next to the production code. Keeping tests separate prevents them from being accidentally included in the firmware and preserves traceability by question.

## Engineering principles

- Single responsibility and small APIs.
- Validation of pointers, sizes, limits, and states.
- Explicit ownership for the only required dynamic allocation, in Question 1.
- No dynamic allocation in real-time routines.
- Monotonic, non-blocking timing that remains correct across counter wraparound.
- Short ISR; UART processing is transferred to a FreeRTOS task through a queue.
- Fixed-size buffers and byte-by-byte framing; C \`struct\` objects are never transmitted directly.
- Short comments explain maintenance decisions instead of restating the code.
- Hardware-independent unit tests for business rules.

## ESP-IDF project structure

Each ESP32 question is an independent project: a root \`CMakeLists.txt\`, a component under \`main/\`, an \`app_main()\` entry point, and options in \`Kconfig.projbuild\`. Source files are explicitly listed in each component to simplify review and prevent accidental inclusion.

> **Important:** the ESP-IDF build system does not support spaces in component paths. To build the firmware, clone or extract this repository to a path such as \`C:\dev\electrolux-embedded-assessment\` or \`~/dev/electrolux-embedded-assessment\`.

## Running all unit tests

Requirements: CMake, a C17 compiler, and optionally Ninja.

\`\`\`sh
cmake -S tests_host -B build/host -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/host --parallel
ctest --test-dir build/host --output-on-failure
\`\`\`

On GCC or Clang with the required runtimes installed, such as Linux or WSL, AddressSanitizer and UndefinedBehaviorSanitizer can also be enabled:

\`\`\`sh
cmake -S tests_host -B build/sanitized -G Ninja -DENABLE_SANITIZERS=ON
cmake --build build/sanitized --parallel
ctest --test-dir build/sanitized --output-on-failure
\`\`\`

## Building an ESP32 question

With the ESP-IDF environment activated, run the following commands from the selected question directory:

\`\`\`sh
idf.py set-target esp32
idf.py menuconfig
idf.py build
idf.py -p PORT flash monitor
\`\`\`

Change the target if the board uses another ESP32 family. Pins, active levels, ramp parameters, baud rate, and addresses are available in the menu for each question.

## Validation scope

Unit tests exercise only portable modules, which makes them fast and deterministic. The ESP-IDF adapters were intentionally kept small and require the following hardware integration tests:

- Question 2: electrical levels, pull configuration, real contact bounce, and protection timing.
- Question 3: frequency and duty cycle on an oscilloscope, boot state, driver behavior, temperature, and protections.
- Question 5: transceiver, termination, three-node operation, collisions, errors, timeout, and retransmission.

Do not connect a power load or mains voltage without schematic review, component sizing, isolation assessment, and a safe laboratory procedure.
