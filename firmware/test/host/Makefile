# Host tests: the firmware built with the host compiler, with the Arduino core
# stubbed (stubs/) and a model of the MCP2515 on SPI.
OUT      ?= build
CXX      ?= c++
CXXFLAGS := -std=c++17 -O1 -g -Wall
INCLUDES := -Istubs
TESTS    := $(basename $(wildcard test_*.cpp))

.PHONY: test clean FORCE
test: $(addprefix $(OUT)/,$(TESTS))
	@status=0; for t in $^; do $$t || status=1; done; exit $$status

# Always rebuilt: a test includes the firmware source itself.
$(OUT)/%: %.cpp FORCE
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) $(INCLUDES) $< -o $@

clean:
	rm -rf $(OUT)
