// Video timing generator for 640x480@60Hz from a 100 MHz system clock
module fsx_timing (
    input  wire       clk,
    input  wire       reset,

    output wire       pixel_enable,  // since we need 25MHz pixel rate from 100MHz clock
    output wire [8:0] x,
    output wire       line_odd,      // odd or even line
    output wire       active,
    output wire       hsync,
    output wire       vsync,

    output wire       render,
    output wire [7:0] render_line,
    output wire       frame_drawn
);

localparam H_ACTIVE      = 10'd640;
localparam H_FRONT_PORCH = 10'd16;
localparam H_SYNC_PULSE  = 10'd96;
localparam H_BACK_PORCH  = 10'd48;
localparam V_ACTIVE      = 10'd480;
localparam V_FRONT_PORCH = 10'd10;
localparam V_SYNC_PULSE  = 10'd2;
localparam V_BACK_PORCH  = 10'd33;

localparam H_SYNC_START = H_ACTIVE + H_FRONT_PORCH;
localparam H_SYNC_END   = H_SYNC_START + H_SYNC_PULSE;
localparam H_TOTAL      = H_SYNC_END + H_BACK_PORCH;
localparam V_SYNC_START = V_ACTIVE + V_FRONT_PORCH;
localparam V_SYNC_END   = V_SYNC_START + V_SYNC_PULSE;
localparam V_TOTAL      = V_SYNC_END + V_BACK_PORCH;

reg [1:0] clk_count;
reg [9:0] h;  // visible pixels first
reg [9:0] v;  // visible lines first

assign x        = h[9:1];
assign line_odd = v[1];

assign pixel_enable = clk_count == 2'd3;
assign active       = h < H_ACTIVE && v < V_ACTIVE;
assign hsync        = !(h >= H_SYNC_START && h < H_SYNC_END);
assign vsync        = !(v >= V_SYNC_START && v < V_SYNC_END);

// Picture line k is drawn during the two lines before it's shown
wire line_start = pixel_enable && h == 10'd0;
wire last_lines = v == V_TOTAL - 10'd2;

assign render      = line_start && (last_lines || (!v[0] && v < V_ACTIVE - 10'd2));
assign render_line = last_lines ? 8'd0 : v[8:1] + 8'd1;
assign frame_drawn = line_start && v == V_ACTIVE;

always @(posedge clk) begin
    if (reset) begin
        clk_count <= 2'd0;
        h         <= 10'd0;
        v         <= V_TOTAL - 10'd3;  // line 0 is drawn before the first frame
    end else begin
        clk_count <= clk_count + 2'd1;
        if (pixel_enable) begin
            if (h == H_TOTAL - 10'd1) begin
                h <= 10'd0;
                v <= v == V_TOTAL - 10'd1 ? 10'd0 : v + 10'd1;
            end else begin
                h <= h + 10'd1;
            end
        end
    end
end

endmodule
