# TESTING — Verification and Debugging Protocol

This file defines how the simulator should be tested and validated.

## Testing goals
- Prevent regressions in simulation behavior
- Catch threading bugs early
- Validate rule calculations
- Verify rendering data preparation
- Confirm the code builds cleanly in the target environment

## Required test categories
### Unit tests
Add unit tests for:
- Rule evaluation
- Particle state updates
- Boundary handling
- Serialization / deserialization if present
- Utility math helpers
- Buffer partitioning or work-splitting logic

### Integration tests
Test end-to-end behaviors such as:
- Spawning particles and running multiple frames
- Applying a rule set across multiple particle types
- Pausing, stepping, and resuming simulation
- Resetting the world
- Loading configuration and seeing the expected result

### Concurrency checks
- Verify multi-threaded updates do not corrupt particle state
- Run repeatable scenarios that compare outputs across runs where appropriate
- Watch for data races, deadlocks, and inconsistent frame results
- Prefer thread-safe patterns with explicit ownership boundaries

### Performance checks
- Measure update time and render preparation time
- Compare single-threaded and multi-threaded behavior when possible
- Track large-particle-count performance regressions
- Avoid introducing avoidable memory allocations in hot paths

## Debugging protocol
When a problem appears:
1. Reproduce it reliably.
2. Reduce it to the smallest failing case.
3. Determine whether the bug is in simulation, threading, rendering, input, or configuration.
4. Add or update a test that captures the issue.
5. Fix the root cause.
6. Re-run the same verification case.

## Acceptance checks
A change is not considered done unless:
- It builds
- Relevant tests pass
- The bug or feature behaves as intended
- No obvious regressions were introduced

## Suggested developer habits
- Use assertions for impossible states
- Log timing and thread boundaries during investigation
- Keep temporary diagnostics easy to remove
- Prefer deterministic test inputs
- Re-run checks after any changes touching concurrency or rendering

Use this file as the required verification standard for all code changes.
