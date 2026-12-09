.DEFAULT_GOAL := help
.PHONY: help ezfomegade ezfomega ezfblue ezfair superfw build-all verify-all verify-harnesses check-isolation check-doc-pointers check-agent check-context
AVAILABLE := $(shell python3 -c 'import json; from pathlib import Path; print(" ".join(p for p in json.load(open("projects.json"))["projects"] if (Path(p)/"project.json").is_file()))')
help:
	@echo "Choose hardware: make ezfomegade | ezfomega | ezfblue | ezfair | superfw [BOARD=sd|lite|chis]"
	@echo "Verify: make verify-ezfomegade | verify-ezfomega | verify-ezfblue | verify-ezfair | verify-superfw"
	@echo "Explicit aggregate: make build-all | verify-all (use -j4 to run lanes in parallel)"
	@echo "Offline repository-wide harness: make verify-harnesses"
	@echo "Agent docs cost: make check-context"
	@echo "Pointer/layout checks: make check-doc-pointers | make check-agent"
ezfomegade ezfomega ezfblue ezfair:
	+python3 scripts/project.py build $@
superfw:
	+python3 scripts/project.py build superfw --board $(if $(BOARD),$(BOARD),sd)
verify-%:
	+python3 scripts/project.py verify $*
build-all: $(AVAILABLE)
verify-all: $(addprefix verify-,$(AVAILABLE))
verify-harnesses:
	python3 harnesses/run.py
check-isolation:
	python3 scripts/project_policy.py
check-doc-pointers:
	python3 scripts/check-doc-pointers.py
check-agent: check-doc-pointers check-isolation
	python3 tests/test-project-isolation.py
	python3 tests/test-project-merges.py
	python3 tests/test-doc-pointers.py
	python3 tests/test-agent-flow.py
	python3 tests/test-hardware-budgets.py
	python3 tests/test-context-cost.py
	python3 tests/test-harness-runner.py
	python3 harnesses/test-shared-pogoshell.py
check-context:
	python3 scripts/audit-context-cost.py
