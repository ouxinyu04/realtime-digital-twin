# Interview Output Guidelines

1. Comments Requirement
- Explicitly mark interview concepts in Chinese comments.
- Example prefix: "// 面试考点: "
- Required comment areas: memory management (smart pointers), concurrency (mutex/condition_variable rationale), memory alignment (pack), TCP state machine reasoning.

2. Code Constraints
- Use standard C++ for threading and locks (std::thread, std::mutex, std::unique_lock) instead of QThread/QMutex.
- Virtual destructors must be explicitly declared for base classes.
- Avoid complex template metaprogramming. Keep logic readable for a junior-mid level developer.

3. Final Architecture Constraints
- Treat the project as a visualization-only digital twin.
- Do not describe the current system as a control system.
- Keep networking, parsing, state modeling, and rendering responsibilities separate.
- Do not add UI-to-device command logic without a new architecture phase.
- `x`, `z`, and `yaw` must be treated as telemetry-reflected state, not local simulation.
