/* crt.c: the C start for programs linked with the disk libc. crt0.asm jumps
 * here with the stack set; it gathers the arguments from the disk image and calls
 * exit(main(...)), so the program's status leaves through __b32_exit (crt0.asm),
 * which returns to the boot ROM with it in r1. libc.a is linked before librt.a, so this __b32_start
 * wins over libc/rt/start.c whenever the libc is there. */
int main(int argc, char **argv);
int __b32_disk_argc(void);
char **__b32_disk_argv(void);
void exit(int status);
void __b32_start(void) {
    exit(main(__b32_disk_argc(), __b32_disk_argv()));
}
