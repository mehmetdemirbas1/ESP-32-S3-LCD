/*
 * Run-time assertion for programming errors (not for recoverable faults:
 * those return status_t).
 *
 * A failed ASSERT calls the registered hook, then board_fatal().
 * Compiled out when NDEBUG is defined (Release build); the expression is
 * then not evaluated, so it must have no side effects.
 */
#ifndef PORT_ASSERT_H
#define PORT_ASSERT_H

/* Called once on failure, before the system stops. Must not block for long. */
typedef void (*assert_hook_t)(const char *file, int line, const char *expr);

void assert_set_hook(assert_hook_t hook);
_Noreturn void assert_fail(const char *file, int line, const char *expr);

#ifdef NDEBUG
#define ASSERT(expr) ((void)0)
#else
#define ASSERT(expr) ((expr) ? (void)0 : assert_fail(__FILE__, __LINE__, #expr))
#endif

/* Compile-time check. */
#define STATIC_ASSERT(expr, msg) _Static_assert(expr, msg)

#endif /* PORT_ASSERT_H */
