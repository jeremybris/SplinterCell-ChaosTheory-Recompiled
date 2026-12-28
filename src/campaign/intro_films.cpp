// Skips the film between the title screen's START and the menus.
#include "app/app.h"
#include "common/intro_films.h"
#include "core/log.h"

using namespace kernel;

// the loading screen's thread holds up the loading: 36 s at 60 frames a second, 17 s at 144
static const bool g_loading = app::g_uncapped_loading = true;

// plays a film to its end or a button: its name, 3 more. ret 10
X86_EXTERN_FUNC(__imp__sub_00014FB3);
X86_FUNC(sub_00014FB3) {
    if (!intro_films::Is(R32(ctx.esp + 4), {"teaser.bik"})) return __imp__sub_00014FB3(ctx, base);
    LOGI("intro: opening film skipped");
    Return(ctx, 0, 4);  // as when the film is missing
}
