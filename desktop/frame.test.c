// The frame diff, on command arrays built by hand: what a host skips, the region it uploads, and how that region is
// merged. No SDL, no ThorVG — the whole file is the Clay types and desktop/clay_frame.c, so check.sh runs it on any
// machine.
#include <stdio.h>
#include <string.h>

#include "clay.h"

#include "clay_frame.c"

static int failures;
static void check(bool ok, const char *what)
{
    if (!ok) failures++, fprintf(stderr, "frame: %s\n", what);
}

static Clay_RenderCommand rect(float x, float y, float w, float h, float r)
{
    Clay_RenderCommand c = {0};
    c.commandType = CLAY_RENDER_COMMAND_TYPE_RECTANGLE;
    c.boundingBox = (Clay_BoundingBox){x, y, w, h};
    c.renderData.rectangle.backgroundColor = (Clay_Color){r, 0, 0, 255};
    return c;
}

static Clay_RenderCommand text(float x, float y, char *chars, int length)
{
    Clay_RenderCommand c = {0};
    c.commandType = CLAY_RENDER_COMMAND_TYPE_TEXT;
    c.boundingBox = (Clay_BoundingBox){x, y, 40, 12};
    c.renderData.text.stringContents = (Clay_StringSlice){.length = length, .chars = chars};
    c.renderData.text.textColor = (Clay_Color){255, 255, 255, 255};
    return c;
}

static Clay_FrameBox box(Clay_FrameRects r) { return Clay_FrameRectsUnion(r); }

int main(void)
{
    Clay_RenderCommand live[3];
    char label[16] = "11:59";
    live[0] = rect(0, 0, 100, 100, 0.1f);
    live[1] = text(4, 4, label, 5);
    live[2] = rect(10, 10, 20, 20, 0.2f);
    Clay_RenderCommandArray frame = {.capacity = 3, .length = 3, .internalArray = live};

    Clay_Frame saved = {0};
    Clay_FrameSave(&saved, &frame);
    bool same = false;
    Clay_FrameRects r = Clay_FrameDiff(&saved, &frame, &same);
    check(same && r.count == 0, "the same frame is the same frame");

    // one element moves: the region covers where it was and where it is, and nothing else
    live[2] = rect(10, 10, 20, 30, 0.2f);
    r = Clay_FrameDiff(&saved, &frame, &same);
    check(!same && r.count == 1, "a taller box is one rectangle");
    check(box(r).x == 10 && box(r).y == 10 && box(r).w == 20 && box(r).h == 30, "the rectangle is the element's own");
    Clay_FrameSave(&saved, &frame);
    live[2] = rect(50, 60, 20, 30, 0.2f);
    r = Clay_FrameDiff(&saved, &frame, &same);
    check(!same && box(r).x == 10 && box(r).y == 10 && box(r).w == 60 && box(r).h == 80,
          "a moved element covers both places");

    // text is the bytes, and the copy keeps them: a page formatting into one buffer must not look unchanged
    Clay_FrameSave(&saved, &frame);
    memcpy(label, "12:00", 5);
    r = Clay_FrameDiff(&saved, &frame, &same);
    check(!same && box(r).y == 4, "a text whose bytes changed is a different frame");
    Clay_FrameSave(&saved, &frame);
    memcpy(label, "11:59", 5); // the source buffer is overwritten with the old text: the saved copy is its own
    r = Clay_FrameDiff(&saved, &frame, &same);
    check(!same, "the saved frame keeps its own text bytes");

    // a command added or dropped is a whole frame: the diff cannot say where
    frame.length = 2;
    r = Clay_FrameDiff(&saved, &frame, &same);
    check(!same && r.count == 0, "another command count is a whole frame");
    frame.length = 3;
    live[2] = rect(50, 60, 20, 30, 0.2f);
    Clay_FrameSave(&saved, &frame);

    // two distant changes are two rectangles, not the band between them: a caret top-left, a row bottom-right
    Clay_RenderCommand far[3];
    far[0] = rect(0, 0, 10, 10, 0.1f);
    far[1] = text(200, 200, label, 5);
    far[2] = rect(600, 400, 20, 12, 0.2f);
    Clay_RenderCommandArray wide = {.capacity = 3, .length = 3, .internalArray = far};
    Clay_Frame wideSaved = {0};
    Clay_FrameSave(&wideSaved, &wide);
    far[0] = rect(0, 0, 10, 10, 0.9f);
    far[2] = rect(600, 400, 20, 12, 0.9f);
    r = Clay_FrameDiff(&wideSaved, &wide, &same);
    check(!same && r.count == 2, "two distant changes are two rectangles");
    check(Clay_FrameRectsArea(r) == 10 * 10 + 20 * 12, "the area is the two boxes', not the band's");
    free(wideSaved.commands), free(wideSaved.text);

    // a colour change inside one box is that box
    live[0] = rect(0, 0, 100, 100, 0.1f);
    live[2] = rect(50, 60, 20, 30, 0.2f);
    Clay_FrameSave(&saved, &frame);
    live[0].renderData.rectangle.backgroundColor = (Clay_Color){0, 0, 1, 1};
    r = Clay_FrameDiff(&saved, &frame, &same);
    check(!same && r.count == 1 && box(r).x == 0 && box(r).w == 100, "a repainted rectangle is its box");

    // the region itself: overlapping boxes merge, a fourth joins the least growth, three is the cap
    Clay_FrameRects rs = {{{0, 0, 0, 0}}, 0};
    Clay_FrameRectsAdd(&rs, (Clay_FrameBox){0, 0, 10, 10});
    Clay_FrameRectsAdd(&rs, (Clay_FrameBox){5, 5, 10, 10});
    check(rs.count == 1 && Clay_FrameBoxArea(rs.boxes[0]) == 225, "overlapping rectangles merge");
    Clay_FrameRectsAdd(&rs, (Clay_FrameBox){100, 100, 10, 10});
    Clay_FrameRectsAdd(&rs, (Clay_FrameBox){200, 200, 10, 10});
    check(rs.count == 3, "three rectangles are held");
    Clay_FrameRectsAdd(&rs, (Clay_FrameBox){300, 300, 10, 10});
    check(rs.count == 3, "a fourth joins instead of growing the region");
    check(Clay_FrameRectsArea(rs) > 0, "the region still holds an area");

    // the threshold: a region is drawn as itself unless it is the whole target (the default limit is 10; the env dial
    // moves it, and the test holds the two ends rather than the number)
    Clay_FrameRects small = {{{0, 0, 10, 10}}, 1};
    check(Clay_FrameRectsPartial(small, 100 * 100), "10 % of the target is partial");
    Clay_FrameRects big = {{{0, 0, 99, 100}}, 1};
    check(Clay_FrameRectsPartial(big, 100 * 100), "99 % of the target is still partial");
    Clay_FrameRects whole = {{{0, 0, 100, 100}}, 1};
    check(!Clay_FrameRectsPartial(whole, 100 * 100), "the whole target is a whole frame");

    free(saved.commands), free(saved.text);
    if (failures) return 1;
    printf("frame: the diff, the copy, the region and the threshold are right\n");
    return 0;
}
