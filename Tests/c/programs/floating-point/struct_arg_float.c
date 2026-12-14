#include <stdio.h>
struct v3 { float x; float y; float z; };
struct sf { char c; float f; };
float len2(struct v3 v) { return v.x * v.x + v.y * v.y + v.z * v.z; }
void setf(struct v3 *p, float s) { p->x = s; p->y = s * 2.0f; p->z = 0.1f; }
float getf(struct sf s) { return s.f + 0.5f; }
int main(void) {
    struct v3 v = { 0.1f, 0.2f, 0.3f };
    struct sf s = { 'k', 0.25f };
    setf(&v, 1.0f / 3.0f);
    printf("l %.9g\n", (double)len2(v));
    printf("v %.9g %.9g %.9g\n", (double)v.x, (double)v.y, (double)v.z);
    printf("g %.9g\n", (double)getf(s));
    return 0;
}
