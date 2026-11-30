// Testbench of the FSX's renderer, fsx_renderer, with its memories and one line
// buffer. Each answers a cycle after its address, as an M9K does.
//
// The memories start from hex files that the test writes. The testbench draws the
// lines of the lines file one by one, with the settings of the plusargs. While a line
// is drawn, it changes the settings to random values, which the renderer must ignore.
// Before each line it fills the line buffer with random entries, so a pixel that isn't
// written shows. After each line it writes the 320 colour indexes of the line buffer as
// one line of hex, then the cycles that the line took.
//
// It stops with an error when the renderer reads an entry in the same cycle as it
// writes it: the read would give the old entry.
//
// The testbench changes its inputs at falling edges, and looks at busy there too.
//
// Plusargs, all required except vcd:
//
//   +patterns=<file> +palettes=<file> +bg_tiles=<file> +bg_palettes=<file>
//   +window_tiles=<file> +window_palettes=<file> +sprites=<file>
//                       the memories, one entry per line in hex; the palettes as the
//                       renderer sees them: the colours of values 3, 2 and 1
//   +scroll_x=<n> +scroll_y=<n> +layers=<n> +tables=<n> +backdrop=<n>
//   +lines=<file>       the lines to draw, one decimal number per line
//   +out=<file>         the drawn lines
//   +vcd=<file>         also dump a waveform
`timescale 1ns / 1ps
module tb_fsx_renderer;

reg clk = 1'b0;
always #5 clk = !clk;

reg        reset = 1'b1;
reg        start = 1'b0;
reg [7:0]  line = 8'd0;
reg [8:0]  scroll_x = 9'd0;
reg [8:0]  scroll_y = 9'd0;
reg [2:0]  layers = 3'd0;
reg [2:0]  tables = 3'd0;
reg [7:0]  backdrop = 8'd0;
wire       busy;

wire [11:0] pattern_addr;
reg  [15:0] pattern_row;
wire [4:0]  palette_addr;
reg  [23:0] palette_colours;
wire [11:0] bg_addr;
reg  [7:0]  bg_tile;
reg  [3:0]  bg_palette;
wire [10:0] window_addr;
reg  [7:0]  window_tile;
reg  [3:0]  window_palette;
wire [6:0]  sprite_addr;
reg  [25:0] sprite_word;

wire [8:0]  buffer_read_addr;
reg  [8:0]  buffer_read_entry;
wire        buffer_write;
wire [8:0]  buffer_write_addr;
wire [8:0]  buffer_write_entry;

fsx_renderer dut (
    .clk(clk),
    .reset(reset),
    .start(start),
    .line(line),
    .scroll_x(scroll_x),
    .scroll_y(scroll_y),
    .layers(layers),
    .tables(tables),
    .backdrop(backdrop),
    .busy(busy),
    .pattern_addr(pattern_addr),
    .pattern_row(pattern_row),
    .palette_addr(palette_addr),
    .palette_colours(palette_colours),
    .bg_addr(bg_addr),
    .bg_tile(bg_tile),
    .bg_palette(bg_palette),
    .window_addr(window_addr),
    .window_tile(window_tile),
    .window_palette(window_palette),
    .sprite_addr(sprite_addr),
    .sprite_word(sprite_word),
    .buffer_read_addr(buffer_read_addr),
    .buffer_read_opaque(buffer_read_entry[8]),
    .buffer_write(buffer_write),
    .buffer_write_addr(buffer_write_addr),
    .buffer_write_entry(buffer_write_entry)
);

// ---- The memories ----

reg [15:0] patterns [0:4095];
reg [23:0] palettes [0:31];
reg [7:0]  bg_tiles [0:4095];
reg [3:0]  bg_palettes [0:4095];
reg [7:0]  window_tiles [0:2047];
reg [3:0]  window_palettes [0:2047];
reg [25:0] sprites [0:127];
reg [8:0]  buffer [0:511];

always @(posedge clk) begin
    pattern_row       <= patterns[pattern_addr];
    palette_colours   <= palettes[palette_addr];
    bg_tile           <= bg_tiles[bg_addr];
    bg_palette        <= bg_palettes[bg_addr];
    window_tile       <= window_tiles[window_addr];
    window_palette    <= window_palettes[window_addr];
    sprite_word       <= sprites[sprite_addr];
    buffer_read_entry <= buffer[buffer_read_addr];
    if (buffer_write)
        buffer[buffer_write_addr] <= buffer_write_entry;
    if (buffer_write && dut.reading_valid && buffer_write_addr == buffer_read_addr)
        $fatal(1, "error: entry %0d is read and written in the same cycle", buffer_write_addr);
end

// ---- Drawing the lines ----

// A missing plusarg stops the testbench
`define PLUSARG(name, format, value) \
    if (!$value$plusargs({name, "=", format}, value)) $fatal(1, "+%0s is missing", name);

integer lines_fd, out_fd, y, x, cycles;
integer set_scroll_x, set_scroll_y, set_layers, set_tables, set_backdrop;
reg [8*256-1:0] path;

initial begin
    `PLUSARG("patterns", "%s", path) $readmemh(path, patterns);
    `PLUSARG("palettes", "%s", path) $readmemh(path, palettes);
    `PLUSARG("bg_tiles", "%s", path) $readmemh(path, bg_tiles);
    `PLUSARG("bg_palettes", "%s", path) $readmemh(path, bg_palettes);
    `PLUSARG("window_tiles", "%s", path) $readmemh(path, window_tiles);
    `PLUSARG("window_palettes", "%s", path) $readmemh(path, window_palettes);
    `PLUSARG("sprites", "%s", path) $readmemh(path, sprites);
    `PLUSARG("scroll_x", "%d", set_scroll_x)
    `PLUSARG("scroll_y", "%d", set_scroll_y)
    `PLUSARG("layers", "%d", set_layers)
    `PLUSARG("tables", "%d", set_tables)
    `PLUSARG("backdrop", "%d", set_backdrop)
    `PLUSARG("lines", "%s", path) lines_fd = $fopen(path, "r");
    `PLUSARG("out", "%s", path) out_fd = $fopen(path, "w");
    if ($value$plusargs("vcd=%s", path)) begin
        $dumpfile(path);
        $dumpvars(0, tb_fsx_renderer);
    end

    repeat (2) @(negedge clk);
    reset <= 1'b0;
    while ($fscanf(lines_fd, "%d", y) == 1) begin
        for (x = 0; x < 512; x = x + 1)
            buffer[x] = $random;
        @(negedge clk);
        start    <= 1'b1;
        line     <= y;
        scroll_x <= set_scroll_x;
        scroll_y <= set_scroll_y;
        layers   <= set_layers;
        tables   <= set_tables;
        backdrop <= set_backdrop;
        @(negedge clk);
        cycles = 1;
        start <= 1'b0;
        while (busy) begin
            line     <= $random;
            scroll_x <= $random;
            scroll_y <= $random;
            layers   <= $random;
            tables   <= $random;
            backdrop <= $random;
            @(negedge clk);
            cycles = cycles + 1;
        end
        for (x = 0; x < 320; x = x + 1)
            $fwrite(out_fd, "%02x", buffer[x][7:0]);
        $fwrite(out_fd, " %0d\n", cycles);
    end
    $fclose(out_fd);
    $finish(0);
end

endmodule
