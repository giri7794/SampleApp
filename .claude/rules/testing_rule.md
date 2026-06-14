# testing_rules.md

## Mandatory Review

Before creating any test artifacts:

1. Review requirements
2. Review architecture
3. Review impacted modules
4. Review existing test coverage
5. Review applicable templates

---

## Output Locations

Documents:

docs/testing/

Unit Tests:

tests/unit/

Integration Tests:

tests/integration/

UI Tests:

tests/ui/

Regression Tests:

tests/regression/

Validation Reports:

docs/validation/

---

## Required Testing Deliverables

Generate as applicable:

* Master Test Plan
* Phase Test Plans
* Unit Tests
* Integration Tests
* UI Tests
* Regression Tests
* Traceability Matrix
* Validation Report

---

## Traceability

Every test shall map to:

Requirement
→ Module
→ Function
→ Test Case

---

## Unit Test Requirements

Generate tests for:

* Public APIs
* Business logic
* Validation logic
* Boundary conditions
* Error handling
* Invalid inputs
* Null inputs
* State transitions

---

## Phase-Based Verification

Create testing phases matching development phases.

For each phase provide:

* Scope
* Entry Criteria
* Exit Criteria
* Risks
* Test Cases
* Validation Checklist

---

## Missing Information Rule

If requirements, architecture, APIs, or design details are missing:

Do not generate assumptions.

Report gaps and request clarification.
