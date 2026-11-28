#include "port/assert.h"

#include <stddef.h>

#include "port/board.h"

static assert_hook_t s_hook;

void assert_set_hook(assert_hook_t hook)
{
    s_hook = hook;
}

_Noreturn void assert_fail(const char *file, int line, const char *expr)
{
    /* Clear the hook first so an assertion inside the hook cannot recurse. */
    assert_hook_t hook = s_hook;

    s_hook = NULL;
    if (hook != NULL) {
        hook(file, line, expr);
    }
    board_fatal();
}
