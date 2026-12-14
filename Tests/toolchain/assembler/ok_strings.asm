Msg1:
    .ds "abc"
Msg2:
    .ds "abcd"
Msg3:
    .ds ""
Msg4:
    .ds "tab\there\r\n\\ \"q\" \0 x"
    .ds "a;b ; not a comment"   ; a comment
    addr2reg Msg4 r1
    halt
