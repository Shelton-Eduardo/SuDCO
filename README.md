# SuDCO
**System-level utilities for Direct Console Output**

A zero-dependency, cross-platform C++ console render engine designed for fast,
deterministic terminal output. Instead of routing frames through buffered
`std::cout` streams, SuDCO writes directly to native OS console handles while
keeping platform-specific headers isolated behind a clean abstraction layer.
