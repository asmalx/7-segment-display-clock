# One place for the commands of both modules (firmware/, font-generator/).
# `make` lists the targets. Windows without make: README, Quick start, has
# the plain commands.
#
# Tools come from the virtual environment that `make setup` makes. With
# PlatformIO from VS Code instead: make PIO=~/.platformio/penv/bin/pio test
# CI runs the coverage targets with the tools on its PATH, so the
# thresholds below are the only copy.

VENV ?= .venv
BIN  := $(abspath $(VENV))/bin
PY   ?= $(BIN)/python
PIO  ?= $(BIN)/pio
GCOVR    ?= $(BIN)/gcovr
COVERAGE ?= $(BIN)/coverage
ENV  ?= esp8266mod          # board for upload / monitor: esp8266mod or upesy_wroom
FONT ?=                     # for make font: a TTF/OTF file
ARGS ?=                     # for make font: more options, e.g. ARGS="--name 3 --preview p.png"

GCOVR_FLAGS := --root . --filter 'lib/' --exclude 'lib/fonts/' \
	--exclude-throw-branches --exclude-unreachable-branches

.PHONY: help setup test firmware-test fontgen-test coverage firmware-coverage \
	fontgen-coverage build upload monitor font font-window check clean

help:
	@echo "make setup              virtual environment with PlatformIO, gcovr, coverage, numpy, pillow"
	@echo "make test               all unit tests (firmware on the PC, font generator)"
	@echo "make coverage           tests with coverage: firmware/coverage/index.html, font-generator/htmlcov/"
	@echo "make build              firmware for both boards"
	@echo "make upload [ENV=...]   build and flash (default ENV=esp8266mod)"
	@echo "make monitor [ENV=...]  serial log"
	@echo "make font FONT=f.ttf [ARGS=...]   font generator, command line"
	@echo "make font-window        font generator, window"
	@echo "make check              what CI runs: coverage with thresholds and both builds"
	@echo "make clean              remove build and coverage output"

setup:
	python3 -m venv $(VENV)
	$(BIN)/pip install -q --upgrade pip
	$(BIN)/pip install -q -r requirements-dev.txt

test: firmware-test fontgen-test

firmware-test:
	cd firmware && $(PIO) test -e native

fontgen-test:
	cd font-generator && $(PY) -m unittest discover -s tests -t .

coverage: firmware-coverage fontgen-coverage

firmware-coverage:
	cd firmware && $(PIO) test -e coverage
	cd firmware && mkdir -p coverage && $(GCOVR) $(GCOVR_FLAGS) \
		--txt coverage/summary.txt --html-details coverage/index.html --print-summary \
		--fail-under-line 95 --fail-under-branch 90 .pio/build/coverage

fontgen-coverage:
	cd font-generator && $(COVERAGE) run -m unittest discover -s tests -t .
	cd font-generator && $(COVERAGE) report && $(COVERAGE) html  # fail_under in .coveragerc

build:
	cd firmware && $(PIO) run -e esp8266mod -e upesy_wroom

upload:
	cd firmware && $(PIO) run -e $(strip $(ENV)) -t upload

monitor:
	cd firmware && $(PIO) device monitor -e $(strip $(ENV))

font:
	@test -n "$(strip $(FONT))" || { echo "usage: make font FONT=path/to/font.ttf [ARGS='--name 3 --preview p.png']"; exit 2; }
	cd font-generator && $(PY) main.py $(abspath $(strip $(FONT))) $(ARGS)

font-window:
	cd font-generator && $(PY) main.py

check: coverage build

clean:
	rm -rf firmware/.pio firmware/coverage font-generator/htmlcov font-generator/.coverage
