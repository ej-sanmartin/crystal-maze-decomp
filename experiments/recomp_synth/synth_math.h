// Matrix helpers of the synthetic demo (x87 sine/cosine: the freestanding
// build has no libm). Include after <d3d.h>. Original code.
#ifndef SYNTH_MATH_H_
#define SYNTH_MATH_H_

// x87 sine/cosine: the freestanding build has no libm.
static inline float sinf_(float x) {
  float r;
  __asm__("fsin" : "=t"(r) : "0"(x));
  return r;
}
static inline float cosf_(float x) {
  float r;
  __asm__("fcos" : "=t"(r) : "0"(x));
  return r;
}

static inline void mat_identity(D3DMATRIX* m) {
  for (int i = 0; i < 16; i++) ((float*)m)[i] = (i % 5 == 0) ? 1.0f : 0.0f;
}
static inline void mat_mul(D3DMATRIX* o, const D3DMATRIX* a, const D3DMATRIX* b) {
  D3DMATRIX r;
  for (int i = 0; i < 4; i++)
    for (int j = 0; j < 4; j++) {
      float s = 0;
      for (int k = 0; k < 4; k++) s += ((const float*)a)[i * 4 + k] * ((const float*)b)[k * 4 + j];
      ((float*)&r)[i * 4 + j] = s;
    }
  *o = r;
}
// Rotation about Y then X (row-vector convention), angles in radians.
static inline void mat_rot(D3DMATRIX* m, float ay, float ax, float tx, float ty, float tz) {
  const float cy = cosf_(ay), sy = sinf_(ay), cx = cosf_(ax), sx = sinf_(ax);
  D3DMATRIX ry, rx;
  mat_identity(&ry); mat_identity(&rx);
  ry._11 = cy; ry._13 = -sy; ry._31 = sy; ry._33 = cy;
  rx._22 = cx; rx._23 = sx; rx._32 = -sx; rx._33 = cx;
  mat_mul(m, &ry, &rx);
  m->_41 = tx; m->_42 = ty; m->_43 = tz;
}
static inline void mat_proj(D3DMATRIX* m, float fov, float aspect, float zn, float zf) {
  float t = sinf_(fov / 2) / cosf_(fov / 2);
  mat_identity(m);
  m->_11 = 1.0f / (t * aspect); m->_22 = 1.0f / t;
  m->_33 = zf / (zf - zn); m->_34 = 1.0f; m->_43 = -zn * zf / (zf - zn); m->_44 = 0.0f;
}

#endif  // SYNTH_MATH_H_
