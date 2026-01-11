<!--
  Sync Impact Report
  ==================
  Version change: 1.3.0 → 1.3.0

  Modified principles: N/A

  Added sections: N/A

  Removed sections: N/A

  Templates requiring updates:
  - .specify/templates/plan-template.md ✅ No changes needed
  - .specify/templates/spec-template.md ✅ No changes needed
  - .specify/templates/tasks-template.md ✅ No changes needed

  Follow-up TODOs: None
-->

# InfluxDB Lite C++ Constitution

## Core Principles

### I. Library-First Design

Every feature MUST be implemented as a self-contained, reusable library component with a clean public API. Libraries MUST be independently testable and documented. This ensures modularity, enables selective compilation, and allows components to be reused or replaced without affecting the entire system.

**Rationale**: A library-first approach prevents monolithic codebases, promotes separation of concerns, and makes the codebase more maintainable and testable.

### II. Modern C++ Standards

The project MUST target C++20 or later standards and leverage modern language features where appropriate. Code MUST follow RAII principles, use smart pointers for memory management, and avoid raw new/delete. The codebase MUST compile with warnings-as-errors enabled and pass static analysis checks.

**Rationale**: Modern C++ features provide better type safety, reduced boilerplate, and clearer intent. RAII prevents resource leaks and simplifies resource management.

### III. Test-First Development (NON-NEGOTIABLE)

For every new feature, unit tests MUST be written before implementation. Tests MUST fail initially (defining the expected behavior) before any production code is written. The Red-Green-Refactor cycle MUST be followed: write failing tests → implement minimal code to pass → refactor for clarity and performance.

**Rationale**: Test-first development ensures testable design, prevents regression bugs, and serves as living documentation of expected behavior.

### IV. API Stability Commitment

Public APIs MUST follow semantic versioning principles. Breaking changes to the public API require a MAJOR version increment. Deprecation warnings MUST be issued at least one minor version before removal. All public API functions MUST have Doxygen-compatible documentation.

**Rationale**: Users depend on stable APIs. Clear versioning and deprecation policies allow users to upgrade confidently and plan migrations.

### V. Performance by Default

The library MUST be designed with performance in mind from the start. Unnecessary heap allocations in hot paths MUST be avoided. The library MUST support both synchronous and asynchronous operation modes. Memory usage MUST be predictable and bounded.

**Rationale**: Time-series databases demand high-throughput, low-latency clients. Performance regressions are costly and difficult to detect after the fact.

### VI. Chinese-First Communication

All output messages, documentation, user-facing text, and project communications MUST use Simplified Chinese as the primary language. Code comments MAY use English for technical accuracy, but API documentation, error messages, logs visible to users, and all project documentation MUST be in Chinese.

**Rationale**: Clear communication in the user's native language improves usability, reduces confusion, and ensures all stakeholders can fully understand project documentation and system behavior.

### VII. No Modification of Upstream

The C++ binding project MUST NOT modify the upstream influxdb-lite Rust project source code. All integration MUST be through:
- Compiling influxdb-lite as a dependency
- Using FFI (cxx/cxx-async) to call existing functions
- Consuming published APIs and data structures

Any required functionality not available in influxdb-lite MUST be requested upstream or implemented within the C++ binding layer itself.

**Rationale**: Maintaining a clean separation between the upstream Rust project and the C++ binding ensures:
- Upstream can evolve independently without coordination
- C++ binding remains compatible with future upstream versions
- Clear ownership boundaries and minimal merge conflicts
- Ability to upgrade influxdb-lite without refactoring the binding

## Quality Standards

### Testing Requirements

All public API functions MUST have corresponding unit tests. Test coverage for core functionality MUST exceed 80%. Integration tests MUST verify end-to-end communication with InfluxDB servers. Edge cases and error conditions MUST be explicitly tested.

### Communication Standards

All user-facing text MUST be in Simplified Chinese:
- Error messages and warnings displayed to users
- Log output intended for operators
- API documentation and usage examples
- Project README and guides
- Code comments MAY use English for technical terms

### Documentation Standards

Every public class, function, and enum MUST have Doxygen documentation including:
- Brief description of purpose
- Parameter descriptions with direction (in/out)
- Return value description
- Preconditions and postconditions
- Thread safety guarantees

### Code Review Requirements

All changes MUST be reviewed before merging. Reviews MUST verify:
- Constitution compliance
- Test coverage adequacy
- Documentation completeness
- Performance impact assessment
- Memory safety verification

## Development Workflow

### Branch Strategy

- Feature branches: `feature/###-description`
- Bugfix branches: `fix/###-description`
- Main branch: `master` (always production-ready)

### Commit Conventions

Commits MUST follow conventional commits format:
- `feat:` New feature
- `fix:` Bug fix
- `docs:` Documentation changes
- `refactor:` Code restructuring without behavior change
- `test:` Adding or modifying tests
- `perf:` Performance improvements

### Continuous Integration

CI MUST verify:
- Compilation on supported platforms (Linux, macOS, Windows)
- Static analysis passes without warnings
- All unit tests pass
- Test coverage thresholds are met
- Documentation builds successfully

## Governance

This constitution SUPERSEDES all other development practices. Amendments require:

1. A documented proposal explaining the change
2. Review by at least one maintainer
3. Migration plan for existing code if applicable
4. Update to all affected templates and documentation

Compliance verification is mandatory for all contributions:
- PR checks MUST verify constitution compliance
- Complexity violations MUST be justified in writing
- Refer to `.specify/templates/plan-template.md` for implementation planning guidance
- Refer to `.specify/templates/spec-template.md` for feature specification format
- Refer to `.specify/templates/tasks-template.md` for task organization

**Version**: 1.3.0 | **Ratified**: 2026-01-01 | **Last Amended**: 2026-01-01
