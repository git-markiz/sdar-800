---
name: ""
overview: ""
todos: []
isProject: false
---

# Wave 3 — Stage 3 (Compile/Dedup) Execution Plan

## Purpose

- Reduce code size and compile complexity after subsystem extraction.
- Remove duplication and legacy wrappers while preserving behavior.

## Scope

- Target files first:
  - `recup_124.ino`
  - `var.ino`
  - `src/runtime_scheduler.cpp`
  - `src/io/*`
  - `src/domain/*`
- Remove only redundant logic and wrappers that are no longer required by active paths.

## Mandatory deliverables

1. Dedup Candidate List:
  - duplicate variables/branches/wrappers and rationale for safe removal.
2. LOC Reduction Report:
  - before/after by file and total delta.
3. Include/Compile Impact Notes:
  - includes moved from headers to sources, forward declarations added, dependency fan-out reduced.
4. Behavioral Parity Checklist:
  - links to verifier outputs confirming no drift.

## Gate policy (hard)

- Gate A: `verifier-behavioral-regression` PASS.
- Gate B: `verifier-safety-sync` + `verifier-fsm-defrost-eev-sync` PASS.
- Gate C: `verifier-timing-jitter-watchdog` + `embedded-resource-monitor` PASS.
- Gate D: `compile.ps1` PASS.
- Reviewer PASS (`senior-compile-dedup-code-reviewer`) valid only if A+B+C+D are PASS.

## No-Go handling

1. Send blocking findings to `sprint-remediation-proxy`.
2. Apply minimal in-scope fixes only.
3. Re-run verification proxy and all required gates.
4. Continue only on GO.

## Completion criteria

- No blocking findings.
- Compile passes consistently.
- Measurable LOC reduction with preserved runtime behavior.

