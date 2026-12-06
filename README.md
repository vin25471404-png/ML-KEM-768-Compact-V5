# Compact V5 for ESP32-C3

**Proposed public release. Rights confirmation is pending.**

Compact V5 is a memory-optimized ML-KEM-768 implementation. This package contains the frozen production C core, associated headers, selected compiler records, analysis scripts, figures, and summary measurements from the existing ESP32-C3 experiments.

The same-image ALT9 evaluation reduced noise-generation and forward-NTT evaluations from 12 to 9. Relative to ALT12, observed cycle savings were 8.74% for encapsulation and 7.32% for decapsulation. Observed fresh-task stack peak fell from 3,476 B for V4 to 2,128 B for V5. The V5 production core occupies 5,840 linked bytes, including SHA-3 and SHAKE. In the matched 901-second workload, V5 used a 2,560 B worker stack reservation in place of V4's 4,096 B reservation. The V5 worker had 280 B of observed margin in that run. These results describe the reported workload on one ESP32-C3.

Start with REPRODUCTION-GUIDE.md. Review the license and third-party notices. Use SHA256SUMS.txt to verify the selected files. The public release decision records consent for each component before publication.
