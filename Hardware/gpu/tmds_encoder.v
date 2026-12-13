// One lane's TMDS encoder, from the DVI 1.0 specification: 8 bits to a 10-bit symbol
// with few transitions and a running DC balance, or a control symbol during blanking
module tmds_encoder (
    input  wire       clk,
    input  wire       enable,   // takes a pixel, whose data came 4 cycles before
    input  wire       active,
    input  wire [7:0] data,
    input  wire [1:0] control,  // sent during blanking
    output reg  [9:0] symbol
);

function [3:0] ones(input [7:0] bits);
    integer i;
    begin
        ones = 4'd0;
        for (i = 0; i < 8; i = i + 1)
            ones = ones + {3'd0, bits[i]};
    end
endfunction

// Fewer transitions by XORing or XNORing each bit with the previous one
wire use_xnor = ones(data) > 4'd4 || (ones(data) == 4'd4 && !data[0]);

reg [8:0] next_q_m;
integer i;

always @(*) begin
    next_q_m[0] = data[0];
    for (i = 1; i < 8; i = i + 1)
        next_q_m[i] = use_xnor ? !(next_q_m[i - 1] ^ data[i]) : next_q_m[i - 1] ^ data[i];
    next_q_m[8] = !use_xnor;
end

// The data holds for the 4 cycles of a pixel, so q_m is ready a cycle later
reg [8:0] q_m;
reg [3:0] q_m_ones;

always @(posedge clk) begin
    q_m      <= next_q_m;
    q_m_ones <= ones(next_q_m[7:0]);
end

// DC balance by keeping track of the difference between ones and zeros sent so far, and in q_m
reg  signed [4:0] balance;
wire signed [4:0] q_m_balance = $signed({1'b0, q_m_ones}) - $signed({1'b0, 4'd8 - q_m_ones});
wire signed [4:0] q_m_8_twice = {3'd0, q_m[8], 1'b0};
wire signed [4:0] not_8_twice = {3'd0, !q_m[8], 1'b0};

always @(posedge clk) begin
    if (enable) begin
        if (!active) begin
            balance <= 5'sd0;
            case (control)
                2'd0: symbol <= 10'b1101010100;
                2'd1: symbol <= 10'b0010101011;
                2'd2: symbol <= 10'b0101010100;
                2'd3: symbol <= 10'b1010101011;
            endcase
        end else if (balance == 5'sd0 || q_m_balance == 5'sd0) begin
            symbol  <= {!q_m[8], q_m[8], q_m[8] ? q_m[7:0] : ~q_m[7:0]};
            balance <= q_m[8] ? balance + q_m_balance : balance - q_m_balance;
        end else if (balance[4] == q_m_balance[4]) begin
            // Both have more ones, or both more zeros: send q_m inverted
            symbol  <= {1'b1, q_m[8], ~q_m[7:0]};
            balance <= balance + q_m_8_twice - q_m_balance;
        end else begin
            symbol  <= {1'b0, q_m[8], q_m[7:0]};
            balance <= balance - not_8_twice + q_m_balance;
        end
    end
end

endmodule
