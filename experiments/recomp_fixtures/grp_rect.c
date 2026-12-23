// Fixture group: user32's rectangle helpers on overlapping, touching, empty
// and inverted rectangles, edge points and NULL arguments. Every result is a
// record compared against Wine's. Original code.
#include "rt.h"

typedef struct { int32_t l, t, r, b; } Rect;

__declspec(dllimport) int WINAPI_ SetRect(Rect*, int, int, int, int);
__declspec(dllimport) int WINAPI_ SetRectEmpty(Rect*);
__declspec(dllimport) int WINAPI_ OffsetRect(Rect*, int, int);
__declspec(dllimport) int WINAPI_ IntersectRect(Rect*, const Rect*,
                                                const Rect*);
__declspec(dllimport) int WINAPI_ EqualRect(const Rect*, const Rect*);
__declspec(dllimport) int WINAPI_ PtInRect(const Rect*, int32_t, int32_t);

static void rec(const char* name, uint32_t in, int ret, const Rect* r) {
  emit(name, in, ret != 0, 1);
  const int32_t* v = &r->l;
  for (unsigned i = 0; i < 4; ++i) emit(name, in, (uint32_t)v[i], 8);
}

void run_rect(void) {
  static const Rect boxes[] = {
      {0, 0, 10, 10}, {5, 5, 20, 20}, {10, 0, 20, 10},
      {3, 3, 3, 9},   {8, 8, 2, 2},   {-4, -4, 4, 4}};
  const unsigned n = sizeof boxes / sizeof boxes[0];
  Rect r = {1, 2, 3, 4};
  rec("rect_set", 0, SetRect(&r, 1, -2, 30, 40), &r);
  rec("rect_offset", 0, OffsetRect(&r, -5, 7), &r);
  rec("rect_set_empty", 0, SetRectEmpty(&r), &r);
  for (unsigned i = 0; i < n; ++i) {
    for (unsigned j = 0; j < n; ++j) {
      SetRect(&r, 9, 9, 9, 9);
      rec("rect_intersect", i * 16 + j,
          IntersectRect(&r, &boxes[i], &boxes[j]), &r);
      emit("rect_equal", i * 16 + j, EqualRect(&boxes[i], &boxes[j]) != 0, 1);
    }
    emit("rect_pt_corner", i,
         PtInRect(&boxes[i], boxes[i].l, boxes[i].t) != 0, 1);
    emit("rect_pt_far", i,
         PtInRect(&boxes[i], boxes[i].r, boxes[i].b) != 0, 1);
    emit("rect_pt_mid", i, PtInRect(&boxes[i], 5, 5) != 0, 1);
  }
  emit("rect_null", 0, SetRect(0, 1, 1, 1, 1) != 0, 1);
  emit("rect_null", 1, SetRectEmpty(0) != 0, 1);
  emit("rect_null", 2, OffsetRect(0, 1, 1) != 0, 1);
  emit("rect_null", 3, IntersectRect(&r, 0, &boxes[0]) != 0, 1);
  emit("rect_null", 4, EqualRect(&boxes[0], 0) != 0, 1);
  emit("rect_null", 5, PtInRect(0, 1, 1) != 0, 1);
}
