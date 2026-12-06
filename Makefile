.PHONY: help deps registry registry-gui registry-dev registry-gui-dev stack stack-gui stack-dev stack-gui-dev configure build install test check integration clean package
WORK_ROOT ?= $(if $(strip $(CDIN_WORK_ROOT)),$(CDIN_WORK_ROOT),.)
BUILD_ROOT ?= $(WORK_ROOT)/build
BUILD_DIR ?= $(BUILD_ROOT)/standalone
export CDIN_WORK_ROOT
# Native Windows shells may not expose the OS variable to GNU Make consistently.
# ComSpec is a second reliable signal; keep python3 for Unix environments.
ifeq ($(OS),Windows_NT)
PYTHON ?= python
else ifneq ($(strip $(ComSpec)),)
PYTHON ?= python
else
PYTHON ?= python3
endif
PREFIX ?= $(WORK_ROOT)/.deps/install
CDIN_FRONTEND_VARIANT ?= tui

help:
	@echo "make deps         install/verify the pinned Kernel 1.2.3 + logger 0.1.0 SDK"
	@echo "make registry     acquire the pinned Registry release and resolve the product"
	@echo "make registry-gui acquire the pinned Registry release for the GUI-SDL profile"
	@echo "make registry-dev build Registry from source (developer-only)"
	@echo "make registry-gui-dev build Registry from source for GUI-SDL (developer-only)"
	@echo "make stack        use pinned Registry binary, then build the selected component profile"
	@echo "make stack-gui    use pinned Registry binary for GUI-SDL + TUI"
	@echo "make stack-dev    hybrid developer stack (Registry + missing components from source)"
	@echo "make stack-gui-dev hybrid GUI-SDL developer stack (Registry + source components + SDL3)"
	@echo "make configure    configure CDIN after a complete stack has been staged"
	@echo "make build        resolve, stage, build, test and install the selected product profile"
	@echo "make install      build, test and install the complete selected profile"
	@echo "make test         run full-stack integration and lifecycle E2E tests"
	@echo "make check        run Pipeline checks and architecture boundaries"
	@echo "make integration  run installed Backend/Runtime lifecycle smoke test"
	@echo "make package      create a source archive"

deps:
	$(PYTHON) scripts/deps.py

registry:
	$(PYTHON) scripts/registry.py --profile "$(CDIN_FRONTEND_VARIANT)"

registry-gui:
	$(PYTHON) scripts/registry.py --profile gui-sdl

registry-dev: deps
	$(PYTHON) scripts/registry.py --profile "$(CDIN_FRONTEND_VARIANT)" --source-build --developer-source-components

registry-gui-dev: deps
	$(PYTHON) scripts/registry.py --profile gui-sdl --source-build --developer-source-components

stack: deps registry
	$(PYTHON) scripts/build_stack.py --profile "$(CDIN_FRONTEND_VARIANT)"

stack-gui: deps registry-gui
	$(PYTHON) scripts/build_stack.py --profile gui-sdl

stack-dev: registry-dev
	$(PYTHON) scripts/build_stack.py --profile "$(CDIN_FRONTEND_VARIANT)" --registry-source-build

stack-gui-dev: registry-gui-dev
	$(PYTHON) scripts/build_stack.py --profile gui-sdl --registry-source-build --build-sdl3-from-source

configure:
	$(PYTHON) scripts/configure.py --build-dir "$(BUILD_DIR)" --prefix "$(PREFIX)" --profile "$(CDIN_FRONTEND_VARIANT)"

build: stack

# build_stack.py owns the full ordered component build, tests, CDIN build and
# installation. Make the common install entry point perform that complete
# operation rather than trying to configure CDIN before its component packages
# have been built and installed.
install: stack
	@echo "CDIN profile $(CDIN_FRONTEND_VARIANT) installed in $(PREFIX)"

test: stack

check:
	pipeline run check

integration:
	"$(PREFIX)/bin/cdin" --check

package:
	$(PYTHON) scripts/package.py

clean:
	$(PYTHON) scripts/clean.py --build-dir "$(BUILD_ROOT)"
