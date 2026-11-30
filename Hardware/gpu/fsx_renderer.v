// Renders a line of the FSX's picture into a line buffer
module fsx_renderer (
    input  wire        clk,
    input  wire        reset,

    input  wire        start,
    input  wire [7:0]  line,
    input  wire [8:0]  scroll_x,
    input  wire [8:0]  scroll_y,
    input  wire [2:0]  layers,          // to draw: background, sprites, window
    input  wire [2:0]  tables,          // pattern table of each
    input  wire [7:0]  backdrop,
    output wire        busy,

    // Tile rendering VRAM
    output wire [11:0] pattern_addr,
    input  wire [15:0] pattern_row,
    output wire [4:0]  palette_addr,
    input  wire [23:0] palette_colours,  // 24 bits as color 0 is transparent
    output wire [11:0] bg_addr,
    input  wire [7:0]  bg_tile,
    input  wire [3:0]  bg_palette,
    output wire [10:0] window_addr,
    input  wire [7:0]  window_tile,
    input  wire [3:0]  window_palette,
    output wire [6:0]  sprite_addr,
    input  wire [25:0] sprite_word,

    // Line buffer
    output wire [8:0]  buffer_read_addr,
    input  wire        buffer_read_opaque,
    output wire        buffer_write,
    output wire [8:0]  buffer_write_addr,
    output wire [8:0]  buffer_write_entry
);

localparam IDLE                     = 4'd0;
localparam TILE_MAP                 = 4'd1;
localparam TILE_MAP_DATA            = 4'd2;
localparam TILE_PATTERN             = 4'd3;
localparam TILE_PATTERN_DATA        = 4'd4;
localparam TILE_PIXELS              = 4'd5;
localparam SPRITE_POSITION          = 4'd6;
localparam SPRITE_ATTRIBUTES        = 4'd7;
localparam SPRITE_ATTRIBUTES_DATA   = 4'd8;
localparam SPRITE_CHECK             = 4'd9;
localparam SPRITE_LEFT              = 4'd10;
localparam SPRITE_LEFT_DATA         = 4'd11;
localparam SPRITE_RIGHT_DATA        = 4'd12;
localparam SPRITE_PIXELS            = 4'd13;
localparam SPRITE_NEXT              = 4'd14;

reg [3:0] state;

// Settings of each line
reg [7:0] y;
reg [8:0] x_scroll;
reg [8:0] y_scroll;
reg [2:0] layers_on;
reg [2:0] layer_tables;
reg [7:0] backdrop_colour;

// ---- Background and window plane ----

reg        window_pass;   // high while the window is drawn
reg [5:0]  tile_count;
reg [3:0]  pixel;
reg [7:0]  tile_number;
reg [3:0]  tile_palette;
reg [15:0] pattern;
reg [23:0] colours;

wire [8:0]  bg_y             = {1'b0, y} + y_scroll;
wire [5:0]  bg_column        = x_scroll[8:3] + tile_count;
wire [10:0] window_row_start = {y[7:3], 5'd0} + {2'd0, y[7:3], 3'd0};  // y / 8 * 40
wire [2:0]  tile_row         = window_pass ? y[2:0] : bg_y[2:0];
wire        tile_table       = window_pass ? layer_tables[2] : layer_tables[0];
wire        last_tile        = tile_count == (window_pass ? 6'd39 : 6'd40);

// x is modulo 1024: -512 to -1 is 512 or more, so off the screen
wire [9:0]  tile_x = {1'b0, tile_count, 3'd0} - (window_pass ? 10'd0 : {7'd0, x_scroll[2:0]});

assign bg_addr     = {bg_y[8:3], bg_column};
assign window_addr = window_row_start + {5'd0, tile_count};

// ---- Sprites ----

reg [5:0]  sprite;
reg [9:0]  sprite_x;
reg [9:0]  sprite_y;
reg [15:0] attributes;
reg [3:0]  sprite_row;
reg [31:0] sprite_pattern;

wire size16 = attributes[15];
wire behind = attributes[14];
wire flip_y = attributes[13];
wire flip_x = attributes[12];

wire signed [10:0] row_in_sprite = $signed({3'd0, y}) - $signed({sprite_y[9], sprite_y});
wire on_line = !row_in_sprite[10] && row_in_sprite < (size16 ? 11'sd16 : 11'sd8);
wire [3:0] flipped_row = flip_y ? (size16 ? ~row_in_sprite[3:0] : {1'b0, ~row_in_sprite[2:0]})
                                : row_in_sprite[3:0];

wire [7:0] left_tile  = attributes[7:0] + {3'd0, sprite_row[3], 4'd0};
wire [7:0] right_tile = left_tile + 8'd1;
wire       last_pixel = pixel == (size16 ? 4'd15 : 4'd7);

assign sprite_addr = {sprite, state == SPRITE_ATTRIBUTES};

// ---- Memory addresses ----

assign pattern_addr = state == SPRITE_LEFT      ? {layer_tables[1], left_tile, sprite_row[2:0]} :
                      state == SPRITE_LEFT_DATA ? {layer_tables[1], right_tile, sprite_row[2:0]} :
                                                  {tile_table, tile_number, tile_row};
assign palette_addr = state == SPRITE_LEFT ? {1'b1, attributes[11:8]} : {1'b0, tile_palette};

// ---- Pixel calculation ----

wire [3:0]  sprite_column = flip_x ? (size16 ? ~pixel : {1'b0, ~pixel[2:0]}) : pixel;

wire        make_pixel   = state == TILE_PIXELS || state == SPRITE_PIXELS;
wire        tile_pixel   = state == TILE_PIXELS;
wire [1:0]  pixel_value  = tile_pixel ? pattern[{~pixel[2:0], 1'b1} -: 2]
                                      : sprite_pattern[{~sprite_column, 1'b1} -: 2];
wire [9:0]  pixel_x      = (tile_pixel ? tile_x : sprite_x) + {6'd0, pixel};
wire [7:0]  pixel_colour = pixel_value == 2'd1 ? colours[7:0] :
                           pixel_value == 2'd2 ? colours[15:8] :
                           pixel_value == 2'd3 ? colours[23:16] : backdrop_colour;

// ---- Writing pixels to line buffer ----

// A pixel first reads its entry, then writes it
reg        reading_valid, writing_valid;
reg [9:0]  reading_x, writing_x;
reg [1:0]  reading_value, writing_value;
reg [7:0]  reading_colour, writing_colour;
reg        reading_background, writing_background;
reg        reading_behind, writing_behind;

wire writing_on_screen = writing_x < 10'd320;

assign buffer_read_addr   = reading_x[8:0];
assign buffer_write       = writing_valid && writing_on_screen &&
                            (writing_background || (writing_value != 2'd0 && !(writing_behind && buffer_read_opaque)));
assign buffer_write_addr  = writing_x[8:0];
assign buffer_write_entry = {writing_background ? writing_value != 2'd0 : buffer_read_opaque, writing_colour};

assign busy = state != IDLE || reading_valid || writing_valid;

always @(posedge clk) begin
    reading_valid      <= make_pixel;
    reading_x          <= pixel_x;
    reading_value      <= pixel_value;
    reading_colour     <= pixel_colour;
    reading_background <= tile_pixel && !window_pass;
    reading_behind     <= !tile_pixel && behind;

    writing_valid      <= reading_valid;
    writing_x          <= reading_x;
    writing_value      <= reading_value;
    writing_colour     <= reading_colour;
    writing_background <= reading_background;
    writing_behind     <= reading_behind;

    if (reset) begin
        state         <= IDLE;
        reading_valid <= 1'b0;
        writing_valid <= 1'b0;
    end else begin
        case (state)
            IDLE:
                if (start) begin
                    y               <= line;
                    x_scroll        <= scroll_x;
                    y_scroll        <= scroll_y;
                    layers_on       <= layers;
                    layer_tables    <= tables;
                    backdrop_colour <= backdrop;
                    window_pass     <= 1'b0;
                    tile_count      <= 6'd0;
                    state           <= TILE_MAP;
                end

            TILE_MAP:
                state <= TILE_MAP_DATA;

            TILE_MAP_DATA: begin
                tile_number  <= window_pass ? window_tile : bg_tile;
                tile_palette <= window_pass ? window_palette : bg_palette;
                state        <= TILE_PATTERN;
            end

            TILE_PATTERN:
                state <= TILE_PATTERN_DATA;

            // Without the background, every pixel is the backdrop
            TILE_PATTERN_DATA: begin
                pattern <= window_pass || layers_on[0] ? pattern_row : 16'd0;
                colours <= palette_colours;
                pixel   <= 4'd0;
                state   <= TILE_PIXELS;
            end

            TILE_PIXELS: begin
                pixel <= pixel + 4'd1;
                if (pixel == 4'd7) begin
                    tile_count <= tile_count + 6'd1;
                    if (!last_tile) begin
                        state <= TILE_MAP;
                    end else if (!window_pass && layers_on[1]) begin
                        sprite <= 6'd63;
                        state  <= SPRITE_POSITION;
                    end else if (!window_pass && layers_on[2]) begin
                        window_pass <= 1'b1;
                        tile_count  <= 6'd0;
                        state       <= TILE_MAP;
                    end else begin
                        state <= IDLE;
                    end
                end
            end

            SPRITE_POSITION:
                state <= SPRITE_ATTRIBUTES;

            // The position comes while the attributes are read
            SPRITE_ATTRIBUTES: begin
                sprite_x <= sprite_word[9:0];
                sprite_y <= sprite_word[25:16];
                state    <= SPRITE_ATTRIBUTES_DATA;
            end

            SPRITE_ATTRIBUTES_DATA: begin
                attributes <= sprite_word[15:0];
                state      <= SPRITE_CHECK;
            end

            SPRITE_CHECK: begin
                sprite_row <= flipped_row;
                state      <= on_line ? SPRITE_LEFT : SPRITE_NEXT;
            end

            SPRITE_LEFT:
                state <= SPRITE_LEFT_DATA;

            // The left tile's row comes while the right tile's is read
            SPRITE_LEFT_DATA: begin
                sprite_pattern[31:16] <= pattern_row;
                colours               <= palette_colours;
                state                 <= SPRITE_RIGHT_DATA;
            end

            SPRITE_RIGHT_DATA: begin
                sprite_pattern[15:0] <= pattern_row;
                pixel                <= 4'd0;
                state                <= SPRITE_PIXELS;
            end

            SPRITE_PIXELS: begin
                pixel <= pixel + 4'd1;
                if (last_pixel)
                    state <= SPRITE_NEXT;
            end

            SPRITE_NEXT:
                if (sprite != 6'd0) begin
                    sprite <= sprite - 6'd1;
                    state  <= SPRITE_POSITION;
                end else if (layers_on[2]) begin
                    window_pass <= 1'b1;
                    tile_count  <= 6'd0;
                    state       <= TILE_MAP;
                end else begin
                    state <= IDLE;
                end

            default:
                state <= IDLE;
        endcase
    end
end

endmodule
