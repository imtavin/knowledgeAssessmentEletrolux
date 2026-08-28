# Question 1 - Array Analysis in C

## Solution

\`array_analyze()\` calculates the mean, minimum, and maximum in one pass while counting even values. In a second pass, it copies those values into an array allocated at the exact required size.

The return type groups all five results in \`array_analysis_t\`. The caller must initialize it with \`array_analysis_init()\` and release the returned array with \`array_analysis_destroy()\`. If an error occurs, a previously valid result remains unchanged.

- Time complexity: \`O(n)\`.
- Additional memory: \`O(k)\`, where \`k\` is the number of even values.
- The sum uses \`long double\`, avoiding overflow in an integer accumulator.
- The allocation size is checked before \`malloc\`.
- An empty array is rejected because mean, minimum, and maximum are undefined.

## Build and run

\`\`\`sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
./build/questao_1
\`\`\`

On Windows, depending on the CMake generator, the executable may be located at \`build/Debug/questao_1.exe\`.

## Tests

\`test/test_array_analysis.c\` verifies statistics, even-value order, negative even values, an input with no even values, safe result reuse, preservation after an error, and invalid arguments. The test stays next to the question code but is compiled into a separate executable so it is not included in the product or firmware.
