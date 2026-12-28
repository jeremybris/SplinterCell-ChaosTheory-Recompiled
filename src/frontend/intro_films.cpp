// Skips the companies' logos at the start, and the rating and title pictures after them.
#include "common/intro_films.h"
#include "core/log.h"

using namespace kernel;

// plays a film to its end or a button: its name, 4 more. ret 14
X86_EXTERN_FUNC(__imp__sub_00015A00);
X86_FUNC(sub_00015A00) {
    if (!intro_films::Is(R32(ctx.esp + 4), {"logos.bik"})) return __imp__sub_00015A00(ctx, base);
    LOGI("intro: logos skipped");
    Return(ctx, 0, 5);  // as when the film is missing
}

// shows a picture over the whole screen: its name, 3 more; whether it did. ret 10. The rating's stays for 3 seconds if shown
X86_EXTERN_FUNC(__imp__sub_00012D60);
X86_FUNC(sub_00012D60) {
    if (!intro_films::Is(R32(ctx.esp + 4), {"esrb.tga", "splintercell3logo.tga"})) return __imp__sub_00012D60(ctx, base);
    LOGI("intro: picture skipped");
    Return(ctx, 0, 4);
}
