void __b32_assert_fail(const char *expr, const char *file, int line);
/* No include guard (C99 7.2): each include follows NDEBUG fresh; the #undef keeps
 * the redefinition legal (C99 6.10.3). */
#undef assert
#ifdef NDEBUG
#define assert(e) ((void)0)
#else
#define assert(e) ((e) ? (void)0 : __b32_assert_fail(#e, __FILE__, __LINE__))
#endif
