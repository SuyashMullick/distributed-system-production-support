# Lessons Learned Log

1. **2026-02-23**: Initial simulations revealed that basic POSIX UDP drops and bit-flips can cause high false-alarm rates if CRC failures are not tolerated properly.
2. **2026-02-23**: Environmental noise strongly correlates with hardware temperature, requiring software-side moving-average filters.
