.POSIX:
.SUFFIXES: .o .c

# All build output goes to build/c/qbe, never into the source tree.
BUILD   ?= ../../build/c/qbe
COMMOBJ  = main.o util.o parse.o abi.o cfg.o mem.o ssa.o alias.o load.o \
           copy.o fold.o simpl.o live.o spill.o rega.o emit.o
TARGOUT  = b32p4/targ.o b32p4/abi.o b32p4/isel.o b32p4/emit.o
OBJ      = $(addprefix $(BUILD)/,$(COMMOBJ) $(TARGOUT))

CC       = cc
CFLAGS   = -std=c99 -O2 -Wall -Wextra -Wpedantic

$(BUILD)/qbe: $(OBJ)
	$(CC) $(LDFLAGS) $(OBJ) -o $@

$(BUILD)/%.o: %.c | $(BUILD)/b32p4
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/b32p4:
	mkdir -p $@

$(OBJ): all.h ops.h
$(addprefix $(BUILD)/,$(TARGOUT)): b32p4/all.h

clean:
	rm -rf $(BUILD)
