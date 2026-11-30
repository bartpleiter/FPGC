// Testbench of the FSX, fsx: whole frames at its outputs.
//
// During the reset, it writes the memories through the CPU's port, from the writes
// file. After the reset, it writes the registers of the registers file, then lets the
// FSX run two frames. The first frame settles: its picture line 0 was never drawn. Of
// the second frame, it writes to +out=<file>:
//
//   sync <hsync> <vsync> <active> <pixels>   the outputs as runs, in the order of the
//                                            pixels, from pixel (0, 0)
//   line <v> <640 colours in hex>            each shown line
//   frame <v> <h>                            where the frame flag rose
//   irq <v> <h>                              where the interrupt rose
//   read <address> <word>                    the reads of the reads file, at the end
//
// It stops with an error when the outputs change other than after a pixel enable.
//
// While the second frame runs, it writes the registers of the events file, each in
// the middle of a line (h = 400). The outputs follow pixel enables: the k-th pixel
// after the reset is pixel (k mod 800, k / 800 mod 525).
//
// Plusargs: +writes=<file> (lines of "<word address> <data>" in hex), +registers=<file>
// and +events=<file> (lines of "<line> <register> <data>": the register's offset / 4,
// and the line, ignored in the registers file), +reads=<file> (a word address in hex
// per line), +out=<file>, and +vcd=<file> with +vcd_lines=<n> to dump the first n lines
// of the second frame.
`timescale 1ns / 1ps
module tb_fsx;

localparam FRAME = 800 * 525;

reg clk = 1'b0;
always #5 clk = !clk;

reg         reset = 1'b1;
reg  [14:0] mem_addr = 15'd0;
reg         mem_write = 1'b0;
reg  [31:0] mem_write_data = 32'd0;
wire [31:0] mem_read_word;
reg  [5:0]  strobes = 6'd0;  // set_scroll_x to configure, by register number
reg  [8:0]  data = 9'd0;
wire        frame_done;
wire        irq;
wire        pixel_enable;
wire [23:0] rgb;
wire        hsync;
wire        vsync;
wire        active;

/* verilator lint_off PINCONNECTEMPTY */
fsx dut (
    .clk(clk),
    .reset(reset),
    .mem_addr(mem_addr),
    .mem_write(mem_write),
    .mem_write_data(mem_write_data),
    .mem_read_word(mem_read_word),
    .set_scroll_x(strobes[0]),
    .set_scroll_y(strobes[1]),
    .set_layers(strobes[2]),
    .set_backdrop(strobes[3]),
    .clear_frame(strobes[4]),
    .configure(strobes[5]),
    .data(data),
    .scroll_x(),
    .scroll_y(),
    .layers(),
    .backdrop(),
    .frame_done(frame_done),
    .irq_enable(),
    .irq(irq),
    .pixel_enable(pixel_enable),
    .rgb(rgb),
    .hsync(hsync),
    .vsync(vsync),
    .active(active)
);
/* verilator lint_on PINCONNECTEMPTY */

// ---- The outputs ----

integer out_fd;
reg enabled_before = 1'b0;  // a pixel enable at the rising edge before
integer pixel = -1;  // the pixel shown at the outputs, counted from the reset
integer run = 0;
reg [2:0] run_sync = 3'd0;
reg last_frame_done = 1'b0;
reg last_irq = 1'b0;

integer h, v;  // of the pixel at the outputs

// The outputs change only after a pixel enable: look at them at the falling edge after
reg [26:0] last_outputs = 27'd0;

always @(negedge clk) begin
    if (!reset && !enabled_before && {rgb, hsync, vsync, active} != last_outputs)
        $fatal(1, "error: the outputs changed without a pixel enable");
    last_outputs = {rgb, hsync, vsync, active};
    if (!reset && enabled_before) begin
        pixel = pixel + 1;
        h = (pixel % FRAME) % 800;
        v = (pixel % FRAME) / 800;
        if (pixel >= FRAME && pixel < 2 * FRAME) begin
            if (pixel == FRAME || {hsync, vsync, active} != run_sync) begin
                if (run > 0)
                    $fwrite(out_fd, "sync %0d %0d %0d %0d\n", run_sync[2], run_sync[1],
                            run_sync[0], run);
                run_sync = {hsync, vsync, active};
                run = 0;
            end
            run = run + 1;
            if (active) begin
                if (h == 0)
                    $fwrite(out_fd, "line %0d ", v);
                $fwrite(out_fd, "%06x", rgb);
                if (h == 639)
                    $fwrite(out_fd, "\n");
            end
        end
    end
    if (pixel >= FRAME && pixel < 2 * FRAME) begin
        if (frame_done && !last_frame_done)
            $fwrite(out_fd, "frame %0d %0d\n", v, h);
        if (irq && !last_irq)
            $fwrite(out_fd, "irq %0d %0d\n", v, h);
    end
    last_frame_done = frame_done;
    last_irq = irq;
end

always @(posedge clk)
    enabled_before <= pixel_enable;

// ---- The CPU's side ----

task write_register(input integer number, input integer value);
    begin
        @(negedge clk);
        strobes        = 6'd1 << number;
        data           = value;
        @(negedge clk);
        strobes        = 6'd0;
    end
endtask

integer fd, address, value, line, number;
reg [8*256-1:0] path;

initial begin
    if (!$value$plusargs("out=%s", path))
        $fatal(1, "+out=<file> is missing");
    out_fd = $fopen(path, "w");

    if (!$value$plusargs("writes=%s", path))
        $fatal(1, "+writes=<file> is missing");
    fd = $fopen(path, "r");
    while ($fscanf(fd, "%h %h", address, value) == 2) begin
        @(negedge clk);
        mem_addr       = address;
        mem_write      = 1'b1;
        mem_write_data = value;
    end
    $fclose(fd);
    @(negedge clk);
    mem_write = 1'b0;
    reset     = 1'b0;

    if (!$value$plusargs("registers=%s", path))
        $fatal(1, "+registers=<file> is missing");
    fd = $fopen(path, "r");
    while ($fscanf(fd, "%d %d %h", line, number, value) == 3)
        write_register(number, value);
    $fclose(fd);

    if (!$value$plusargs("events=%s", path))
        $fatal(1, "+events=<file> is missing");
    fd = $fopen(path, "r");
    wait (pixel == FRAME);
    while ($fscanf(fd, "%d %d %h", line, number, value) == 3) begin
        wait (pixel == FRAME + line * 800 + 400);
        write_register(number, value);
    end
    $fclose(fd);

    wait (pixel == 2 * FRAME);
    $fwrite(out_fd, "sync %0d %0d %0d %0d\n", run_sync[2], run_sync[1], run_sync[0], run);

    if (!$value$plusargs("reads=%s", path))
        $fatal(1, "+reads=<file> is missing");
    fd = $fopen(path, "r");
    while ($fscanf(fd, "%h", address) == 1) begin
        @(negedge clk);
        mem_addr = address;
        @(negedge clk);
        $fwrite(out_fd, "read %04x %08x\n", address, mem_read_word);
    end
    $fclose(fd);
    $fclose(out_fd);
    $finish(0);
end

// The waveform: the first vcd_lines lines of the second frame
integer vcd_lines;
reg [8*256-1:0] vcd_path;

initial begin
    if ($value$plusargs("vcd=%s", vcd_path)) begin
        if (!$value$plusargs("vcd_lines=%d", vcd_lines))
            vcd_lines = 4;
        $dumpfile(vcd_path);
        $dumpvars(0, tb_fsx);
        $dumpoff;
        wait (pixel == FRAME);
        $dumpon;
        wait (pixel == FRAME + vcd_lines * 800);
        $dumpoff;
    end
end

endmodule
