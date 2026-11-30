// Testbench of the FSX, fsx: whole frames, as the display's registers and on the HDMI
// pins.
//
// During the reset, it writes the memories through the CPU's port, from the writes
// file. After the reset, it writes the registers of the registers file, then lets the
// FSX run its first frame, which starts 3 lines after the reset, once picture line 0
// is drawn. Of that frame, it writes to +out=<file>:
//
//   sync <hsync> <vsync> <active> <pixels>   the outputs as runs, in the order of the
//                                            pixels, from pixel (0, 0)
//   line <v> <640 colours in hex>            each shown line
//   frame <v> <h>                            where the frame flag rose
//   irq <v> <h>                              where the interrupt rose
//   read <address> <word>                    the reads of the reads file, at the end
//
// The outputs are the display's registers rgb, hsync, vsync and active. It stops with an
// error when they change other than after a pixel enable, or when an N pin of HDMI
// isn't the inverse of its P pin.
//
// With +hdmi=<file>, it also writes the HDMI pins from the start of the frame until 8
// pixels after its end: their P levels in the middle of each half cycle of the
// 125 MHz clock, as a hex digit (clock, red, green, blue), 64 digits per line.
//
// While the frame runs, it writes the registers of the events file, each in the middle
// of a line (h = 400). The outputs follow pixel enables: the k-th pixel after the frame
// starts is pixel (k mod 800, k / 800).
//
// Plusargs: +writes=<file> (lines of "<word address> <data>" in hex), +registers=<file>
// and +events=<file> (lines of "<line> <register> <data>": the register's offset / 4,
// and the line, ignored in the registers file), +reads=<file> (a word address in hex
// per line), +out=<file>, +hdmi=<file>, and +vcd=<file> with +vcd_lines=<n> to dump the
// first n lines of the frame.
`timescale 1ns / 1ps
module tb_fsx;

localparam FRAME = 800 * 525;
localparam START = 3 * 800;  // the frame starts after the lines 522 to 524

// The clocks of the PLL, in phase: a rising edge of all three every 40 ns
reg clk = 1'b0;
reg clk_25 = 1'b0;
reg clk_125 = 1'b0;
always #5 clk = !clk;

initial begin
    #5;
    forever begin
        clk_25 = 1'b1;
        #20;
        clk_25 = 1'b0;
        #20;
    end
end

initial begin
    #5;
    forever begin
        clk_125 = 1'b1;
        #4;
        clk_125 = 1'b0;
        #4;
    end
end

reg         reset = 1'b1;
reg  [14:0] mem_addr = 15'd0;
reg         mem_write = 1'b0;
reg  [31:0] mem_write_data = 32'd0;
wire [31:0] mem_read_word;
reg  [5:0]  strobes = 6'd0;  // set_scroll_x to configure, by register number
reg  [8:0]  data = 9'd0;
wire        frame_done;
wire        irq;
wire [3:0]  hdmi_p;
wire [3:0]  hdmi_n;

wire        pixel_enable = dut.pixel_enable;
wire [23:0] rgb          = dut.rgb;
wire        hsync        = dut.hsync;
wire        vsync        = dut.vsync;
wire        active       = dut.active;

/* verilator lint_off PINCONNECTEMPTY */
fsx dut (
    .clk(clk),
    .clk_25(clk_25),
    .clk_125(clk_125),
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
    .hdmi_p(hdmi_p),
    .hdmi_n(hdmi_n)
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
        h = (pixel - START) % 800;
        v = (pixel - START) / 800;
        if (pixel >= START && pixel < START + FRAME) begin
            if (pixel == START || {hsync, vsync, active} != run_sync) begin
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
    if (pixel >= START && pixel < START + FRAME) begin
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
    wait (pixel == START);
    while ($fscanf(fd, "%d %d %h", line, number, value) == 3) begin
        wait (pixel == START + line * 800 + 400);
        write_register(number, value);
    end
    $fclose(fd);

    wait (pixel == START + FRAME + 8);
    if (hdmi_fd != 0)
        $fclose(hdmi_fd);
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

// ---- The HDMI pins ----

integer hdmi_fd = 0;
integer hdmi_digits = 0;
reg [8*256-1:0] hdmi_path;

initial
    if ($value$plusargs("hdmi=%s", hdmi_path))
        hdmi_fd = $fopen(hdmi_path, "w");

always @(clk_125) begin
    #2;
    if (!reset && hdmi_n !== ~hdmi_p)
        $fatal(1, "error: the N pins %b aren't the inverse of the P pins %b", hdmi_n, hdmi_p);
    if (hdmi_fd != 0 && pixel >= START && pixel < START + FRAME + 8) begin
        $fwrite(hdmi_fd, "%h", hdmi_p);
        hdmi_digits = hdmi_digits + 1;
        if (hdmi_digits % 64 == 0)
            $fwrite(hdmi_fd, "\n");
    end
end

// The waveform: the first vcd_lines lines of the frame
integer vcd_lines;
reg [8*256-1:0] vcd_path;

initial begin
    if ($value$plusargs("vcd=%s", vcd_path)) begin
        if (!$value$plusargs("vcd_lines=%d", vcd_lines))
            vcd_lines = 4;
        $dumpfile(vcd_path);
        $dumpvars(0, tb_fsx);
        $dumpoff;
        wait (pixel == START);
        $dumpon;
        wait (pixel == START + vcd_lines * 800);
        $dumpoff;
    end
end

endmodule
