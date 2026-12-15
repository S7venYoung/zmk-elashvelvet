#include <assert.h>
#include "wire.h"

int main(void) {
    struct peer p[PEERS] = {0};
    struct frame f = {.version = LINK_VERSION, .source = PAD_ID, .kind = STATE, .serial = 255};
    assert(sizeof(f) == 28);
    assert(owns_key(LEFT_ID, 55) && owns_key(RIGHT_ID, 60) && !owns_key(RIGHT_ID, 61));
    assert(!owns_key(PAD_ID, 60) && owns_key(PAD_ID, 61) && owns_key(PAD_ID, 76));
    assert(!owns_key(PAD_ID, 77) && !owns_key(3, 1));
    for (int i=0; i<77; i++)
        assert(owns_key(LEFT_ID,i) + owns_key(RIGHT_ID,i) + owns_key(PAD_ID,i) == 1);
    f.data[0] = 1;
    assert(!accept_state(&p[2], &f, 0));
    f.data[0] = 0;
    f.data[9] = 16;
    assert(accept_state(&p[2], &f, UINT32_MAX - 20));
    assert(!accept_state(&p[2], &f, 1));
    f.serial = 0;
    assert(accept_state(&p[2], &f, 10));
    f.serial = 255;
    assert(!accept_state(&p[2], &f, 11));
    assert(!expired(&p[2], 709) && expired(&p[2], 710));
    assert(!expired(&p[0], 710) && !expired(&p[1], 710));
    assert(accept_state(&p[2], &f, 711));
    f.version++;
    assert(!accept_state(&p[2], &f, 1800));
}
