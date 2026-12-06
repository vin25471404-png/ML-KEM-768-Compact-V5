# Recorded production build scope

| Item | Recorded value |
|---|---|
| Target | ESP32-C3, RISC-V RV32IMC with the Zicsr and Zifencei extensions |
| Clock | 160 MHz |
| SDK and compiler | ESP-IDF 5.5.0 and Espressif GCC 14.2.0 |
| Core optimization | -Os, function/data sections, LTO disabled |
| C dialect | GNU C17 |
| Linked core | 5,840 B including SHA-3/SHAKE and the linked API |
| Writable static RAM for the production core | 0 B in the archived production image |

The relocated set includes the production translation units and headers, the archived compiler flag selection and the measured footprint. Exact SDK libraries, linker inputs and application firmware are part of the controlled experiment environment.
