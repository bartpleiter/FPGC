# The C toolchain: the tools, then libc, which they build.
TOOLS = b32as b32ar b32ld b32objdump b32cc

all: $(TOOLS) libc

$(TOOLS) libc:
	$(MAKE) -C $@

libc: b32as b32ar b32cc

clean:
	for d in $(TOOLS) libc; do $(MAKE) -C $$d clean; done

.PHONY: all clean $(TOOLS) libc
