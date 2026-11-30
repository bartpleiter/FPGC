// FSX (Frame Synthesizer), the GPU of the FPGC
module fsx (
    input  wire        clk,
    input  wire        clk_25,          // in phase with clk, for HDMI
    input  wire        clk_125,
    input  wire        reset,

    // VRAM
    input  wire [14:0] mem_addr,
    input  wire        mem_write,
    input  wire [31:0] mem_write_data,
    output reg  [31:0] mem_read_word,

    // Registers
    input  wire        set_scroll_x,
    input  wire        set_scroll_y,
    input  wire        set_layers,
    input  wire        set_backdrop,
    input  wire        clear_frame,
    input  wire        configure,
    input  wire [8:0]  data,
    output reg  [8:0]  scroll_x,
    output reg  [8:0]  scroll_y,
    output reg  [6:0]  layers,
    output reg  [7:0]  backdrop,
    output reg         frame_done,
    output reg         irq_enable,
    output wire        irq,

    // HDMI: clock, red, green, blue
    output wire [3:0]  hdmi_p,
    output wire [3:0]  hdmi_n
);

localparam PATTERNS        = 3'd0;
localparam PALETTES        = 3'd1;
localparam COLOURS         = 3'd2;
localparam BG_TILES        = 3'd3;
localparam BG_PALETTES     = 3'd4;
localparam WINDOW_TILES    = 3'd5;
localparam WINDOW_PALETTES = 3'd6;
localparam SPRITES         = 3'd7;

// ---- Registers ----

wire frame_drawn;

always @(posedge clk) begin
    if (reset) begin
        scroll_x   <= 9'd0;
        scroll_y   <= 9'd0;
        layers     <= 7'd0;
        backdrop   <= 8'd0;
        frame_done <= 1'b0;
        irq_enable <= 1'b0;
    end else begin
        if (set_scroll_x)
            scroll_x <= data;
        if (set_scroll_y)
            scroll_y <= data;
        if (set_layers)
            layers <= {data[6:4], 1'b0, data[2:0]};
        if (set_backdrop)
            backdrop <= data[7:0];
        if (configure)
            irq_enable <= data[0];
        frame_done <= frame_drawn || (frame_done && !clear_frame);
    end
end

assign irq = frame_done && irq_enable;

// ---- Memories ----

wire [2:0]  slot  = mem_addr[14:12];
wire [11:0] index = mem_addr[11:0];

// A sprite's first word keeps x and y, its second the tile, palette and flags
wire [25:0] sprite_bits = index[0] ? {10'd0, mem_write_data[15:0]}
                                   : {mem_write_data[25:16], 6'd0, mem_write_data[9:0]};

wire [11:0] pattern_addr;
wire [4:0]  palette_addr;
wire [11:0] bg_addr;
wire [10:0] window_addr;
wire [6:0]  sprite_addr;
wire [7:0]  colour_addr;

wire [15:0] pattern_row,     cpu_pattern;
wire [23:0] palette_colours, cpu_palette;
wire [23:0] colour,          cpu_colour;
wire [7:0]  bg_tile,         cpu_bg_tile;
wire [3:0]  bg_palette,      cpu_bg_palette;
wire [7:0]  window_tile,     cpu_window_tile;
wire [3:0]  window_palette,  cpu_window_palette;
wire [25:0] sprite_word,     cpu_sprite;

fsx_ram #(.WIDTH(16), .ADDR_BITS(12)) patterns (
    .clk(clk),
    .cpu_addr(index), .cpu_write(mem_write && slot == PATTERNS),
    .cpu_write_data(mem_write_data[15:0]), .cpu_read_data(cpu_pattern),
    .read_addr(pattern_addr), .read_data(pattern_row)
);

fsx_ram #(.WIDTH(24), .ADDR_BITS(5)) palettes (
    .clk(clk),
    .cpu_addr(index[4:0]), .cpu_write(mem_write && slot == PALETTES),
    .cpu_write_data(mem_write_data[31:8]), .cpu_read_data(cpu_palette),
    .read_addr(palette_addr), .read_data(palette_colours)
);

fsx_ram #(.WIDTH(24), .ADDR_BITS(8)) colours (
    .clk(clk),
    .cpu_addr(index[7:0]), .cpu_write(mem_write && slot == COLOURS),
    .cpu_write_data(mem_write_data[23:0]), .cpu_read_data(cpu_colour),
    .read_addr(colour_addr), .read_data(colour)
);

fsx_ram #(.WIDTH(8), .ADDR_BITS(12)) bg_tiles (
    .clk(clk),
    .cpu_addr(index), .cpu_write(mem_write && slot == BG_TILES),
    .cpu_write_data(mem_write_data[7:0]), .cpu_read_data(cpu_bg_tile),
    .read_addr(bg_addr), .read_data(bg_tile)
);

fsx_ram #(.WIDTH(4), .ADDR_BITS(12)) bg_palettes (
    .clk(clk),
    .cpu_addr(index), .cpu_write(mem_write && slot == BG_PALETTES),
    .cpu_write_data(mem_write_data[3:0]), .cpu_read_data(cpu_bg_palette),
    .read_addr(bg_addr), .read_data(bg_palette)
);

fsx_ram #(.WIDTH(8), .ADDR_BITS(11)) window_tiles (
    .clk(clk),
    .cpu_addr(index[10:0]), .cpu_write(mem_write && slot == WINDOW_TILES),
    .cpu_write_data(mem_write_data[7:0]), .cpu_read_data(cpu_window_tile),
    .read_addr(window_addr), .read_data(window_tile)
);

fsx_ram #(.WIDTH(4), .ADDR_BITS(11)) window_palettes (
    .clk(clk),
    .cpu_addr(index[10:0]), .cpu_write(mem_write && slot == WINDOW_PALETTES),
    .cpu_write_data(mem_write_data[3:0]), .cpu_read_data(cpu_window_palette),
    .read_addr(window_addr), .read_data(window_palette)
);

fsx_ram #(.WIDTH(26), .ADDR_BITS(7)) sprites (
    .clk(clk),
    .cpu_addr(index[6:0]), .cpu_write(mem_write && slot == SPRITES),
    .cpu_write_data(sprite_bits), .cpu_read_data(cpu_sprite),
    .read_addr(sprite_addr), .read_data(sprite_word)
);

// The CPU's word, from the memory of the address before
reg [2:0] read_slot;

always @(posedge clk)
    read_slot <= slot;

always @(*) begin
    case (read_slot)
        PATTERNS:        mem_read_word = {16'd0, cpu_pattern};
        PALETTES:        mem_read_word = {cpu_palette, 8'd0};
        COLOURS:         mem_read_word = {8'd0, cpu_colour};
        BG_TILES:        mem_read_word = {24'd0, cpu_bg_tile};
        BG_PALETTES:     mem_read_word = {28'd0, cpu_bg_palette};
        WINDOW_TILES:    mem_read_word = {24'd0, cpu_window_tile};
        WINDOW_PALETTES: mem_read_word = {28'd0, cpu_window_palette};
        default:         mem_read_word = {6'd0, cpu_sprite};
    endcase
end

// ---- Timing and renderer ----

wire       pixel_enable;
wire [8:0] display_x;
wire       display_line_odd;
wire       timing_active;
wire       timing_hsync;
wire       timing_vsync;
wire       render;
wire [7:0] render_line;

fsx_timing timing (
    .clk(clk),
    .reset(reset),
    .pixel_enable(pixel_enable),
    .x(display_x),
    .line_odd(display_line_odd),
    .active(timing_active),
    .hsync(timing_hsync),
    .vsync(timing_vsync),
    .render(render),
    .render_line(render_line),
    .frame_drawn(frame_drawn)
);

wire       drawing;
wire [8:0] buffer_read_addr;
wire       buffer_read_opaque;
wire       buffer_write;
wire [8:0] buffer_write_addr;
wire [8:0] buffer_write_entry;

fsx_renderer renderer (
    .clk(clk),
    .reset(reset),
    .start(render),
    .line(render_line),
    .scroll_x(scroll_x),
    .scroll_y(scroll_y),
    .layers(layers[2:0]),
    .tables(layers[6:4]),
    .backdrop(backdrop),
    .busy(drawing),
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
    .buffer_read_opaque(buffer_read_opaque),
    .buffer_write(buffer_write),
    .buffer_write_addr(buffer_write_addr),
    .buffer_write_entry(buffer_write_entry)
);

// ---- Line buffers ----

reg drawing_line_odd;

always @(posedge clk)
    if (render)
        drawing_line_odd <= render_line[0];

reg [8:0] even_buffer [0:511];
reg [8:0] odd_buffer [0:511];
reg [8:0] even_entry;
reg [8:0] odd_entry;

integer i;
initial
    for (i = 0; i < 512; i = i + 1) begin
        even_buffer[i] = 9'd0;
        odd_buffer[i]  = 9'd0;
    end

wire drawing_in_even = drawing && !drawing_line_odd;
wire drawing_in_odd  = drawing && drawing_line_odd;

always @(posedge clk) begin
    if (buffer_write && !drawing_line_odd)
        even_buffer[buffer_write_addr] <= buffer_write_entry;
    if (buffer_write && drawing_line_odd)
        odd_buffer[buffer_write_addr] <= buffer_write_entry;
    even_entry <= even_buffer[drawing_in_even ? buffer_read_addr : display_x];
    odd_entry  <= odd_buffer[drawing_in_odd ? buffer_read_addr : display_x];
end

assign buffer_read_opaque = drawing_line_odd ? odd_entry[8] : even_entry[8];

// ---- Display ----

assign colour_addr = display_line_odd ? odd_entry[7:0] : even_entry[7:0];

reg [23:0] rgb;
reg        hsync;
reg        vsync;
reg        active;

always @(posedge clk) begin
    if (pixel_enable) begin
        rgb    <= colour;
        hsync  <= timing_hsync;
        vsync  <= timing_vsync;
        active <= timing_active;
    end
end

// ---- HDMI ----

wire [9:0] red_symbol;
wire [9:0] green_symbol;
wire [9:0] blue_symbol;

tmds_encoder red_encoder (
    .clk(clk),
    .enable(pixel_enable),
    .active(active),
    .data(rgb[23:16]),
    .control(2'd0),
    .symbol(red_symbol)
);

tmds_encoder green_encoder (
    .clk(clk),
    .enable(pixel_enable),
    .active(active),
    .data(rgb[15:8]),
    .control(2'd0),
    .symbol(green_symbol)
);

tmds_encoder blue_encoder (
    .clk(clk),
    .enable(pixel_enable),
    .active(active),
    .data(rgb[7:0]),
    .control({vsync, hsync}),
    .symbol(blue_symbol)
);

hdmi_serializer serializer (
    .clk_25(clk_25),
    .clk_125(clk_125),
    .symbols({red_symbol, green_symbol, blue_symbol}),
    .pins_p(hdmi_p),
    .pins_n(hdmi_n)
);

endmodule
