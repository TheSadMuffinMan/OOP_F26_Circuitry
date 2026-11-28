TEST = pytest
TEST_ARGS = -s --verbose --color=yes
TYPE_CHECK = mypy --strict --allow-untyped-decorators --ignore-missing-imports
STYLE_CHECK = flake8
COVERAGE = python -m pytest --cov=src --cov-report=term-missing
SRC = ./src
TESTS = ./tests

PY_FILES = $(shell find $(SRC) $(TESTS) -name '*.py' 2>/dev/null)

# PlantUML is downloaded once into .cache/ (git-ignored). It needs Java and
# Graphviz, which the Dockerfile installs.
PLANTUML_VERSION = 1.2024.7
PLANTUML_JAR = .cache/plantuml-$(PLANTUML_VERSION).jar
PLANTUML_URL = https://github.com/plantuml/plantuml/releases/download/v$(PLANTUML_VERSION)/plantuml-$(PLANTUML_VERSION).jar
DIAGRAMS = docs/diagrams

.PHONY: all
all: check-style check-type run-test clean
	@echo "All checks passed"

.PHONY: check-type
check-type:
	@if [ -z "$(PY_FILES)" ]; then \
		echo "No Python files found; skipping type check"; \
	else \
		$(TYPE_CHECK) $(SRC); \
	fi

.PHONY: check-style
check-style:
	$(STYLE_CHECK) $(SRC) $(TESTS)

# discover and run all tests
.PHONY: run-test
run-test:
	@$(TEST) $(TEST_ARGS) $(TESTS); ec=$$?; \
	if [ $$ec -eq 5 ]; then echo "No tests collected under $(TESTS)"; exit 0; fi; \
	exit $$ec

.PHONY: run-coverage
run-coverage:
	@$(COVERAGE) $(TESTS); ec=$$?; \
	if [ $$ec -eq 5 ]; then echo "No tests collected under $(TESTS)"; exit 0; fi; \
	exit $$ec

# play the game in this terminal (Q quits)
.PHONY: run
run:
	PYTHONPATH=$(SRC) python -m circuitry

# render every docs/diagrams/*.puml to docs/diagrams/png/
.PHONY: diagrams
diagrams: $(PLANTUML_JAR)
	java -Djava.awt.headless=true -jar $(PLANTUML_JAR) -failfast2 -tpng -o png $(DIAGRAMS)/*.puml
	@echo "Diagrams written to $(DIAGRAMS)/png/"

$(PLANTUML_JAR):
	mkdir -p $(dir $@)
	curl -fsSL -o $@ $(PLANTUML_URL)

.PHONY: clean
clean:
	# remove all caches recursively
	rm -rf `find . -type d -name __pycache__` # remove all pycache
	rm -rf `find . -type d -name .pytest_cache` # remove all pytest cache
	rm -rf `find . -type d -name .mypy_cache` # remove all mypy cache
	rm -rf `find . -type d -name .hypothesis` # remove all hypothesis cache
	rm -rf `find . -name .coverage` # remove all coverage cache
