/* Dump the embedded wireless-share page exactly as the plugin would serve it.
 * Build with the same -DZVP_LANG_* flag as the firmware build under test:
 *   gcc -Iinclude -DZVP_LANG_VI=1 tests/web/dump_share_page.c -o dump && ./dump > page.html
 * Used by tests/web/ui.test.mjs so the browser tests run against the real artifact,
 * not against web/index.html. */
#include <stdio.h>
#include <stdlib.h>

#include "zvp_share_web.h"

int main(void)
{
    size_t len = sizeof(g_zvp_share_index_html) - 1u;
    if (fwrite(g_zvp_share_index_html, 1u, len, stdout) != len) {
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
