.POSIX:

# All build output goes to build/c/cproc, never into the source tree.
BACKEND  = qbe
BUILD   ?= ../../build/c/cproc
CC       = cc
CFLAGS   = -std=c99 -O2 -Wall -Wextra -Wpedantic

SRC=\
	attr.c\
	decl.c\
	eval.c\
	expr.c\
	init.c\
	main.c\
	map.c\
	pp.c\
	scan.c\
	scope.c\
	stmt.c\
	targ.c\
	token.c\
	tree.c\
	type.c\
	utf.c\
	util.c\
	$(BACKEND).c
OBJ=$(addprefix $(BUILD)/,$(SRC:.c=.o))

$(BUILD)/cproc: $(OBJ)
	$(CC) $(LDFLAGS) -o $@ $(OBJ)

$(BUILD)/%.o: %.c util.h cc.h | $(BUILD)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD):
	mkdir -p $@

$(BUILD)/qbe.o: ops.h
$(BUILD)/main.o: arg.h

.PHONY: all clean
all: $(BUILD)/cproc
clean:
	rm -rf $(BUILD)
