/* Included in dipstick.c, only for DT_F1_S21. Keep the original record ABI.
 * S21 uses formerly unused rows 3/4, plus a self-checking trailer in slot padding.
 * No new flash pages; an S21-only slot has no valid S11 header. GPL-3.0-or-later. */
#include "s21_math.h"
#define S21_MAGIC 0x31325346u
#define S21_ISO 4
#define S21_TRACK 3
#define S21_SLOT_BYTES 0x2000u
typedef struct { uint32_t magic, lo, hi, points, sum; } s21_meta_t;
_Static_assert(sizeof(properties_t)+sizeof(s21_meta_t)<=S21_SLOT_BYTES,"S21 trailer fits");
_Static_assert(offsetof(properties_t,_cal_data)==28,"S11 record ABI changed");
_Static_assert(sizeof(properties_t)==8072,"S11 record size changed");
static uint32_t s21_sum(const properties_t *p, const s21_meta_t *m) {
  return checksum(m,offsetof(s21_meta_t,sum)) ^ checksum(p->_cal_data[S21_TRACK],sizeof p->_cal_data[0]) ^
    ((checksum(p->_cal_data[S21_ISO],sizeof p->_cal_data[0])<<1) | (checksum(p->_cal_data[S21_ISO],sizeof p->_cal_data[0])>>31));
}
static const s21_meta_t *s21_get(int slot) {
  if (slot<0 || slot>=SAVEAREA_MAX) return NULL;
  const properties_t *p=(const properties_t *)SLOT_ADDR(slot);
  const s21_meta_t *m=(const s21_meta_t *)(SLOT_ADDR(slot)+sizeof(properties_t));
  if (m->magic!=S21_MAGIC || m->lo<FREQUENCY_MIN || m->hi>FREQUENCY_MAX || m->hi<=m->lo ||
      m->points<SWEEP_POINTS_MIN || m->points>SWEEP_POINTS_MAX || m->sum!=s21_sum(p,m)) return NULL;
  return m;
}
/* spi_buffer is a scratch area only while the UI is not drawing. */
static int s21_write_slot(int slot, const s21_meta_t *meta, const float track[][2], const float iso[][2]) {
  if (slot<0 || slot>=SAVEAREA_MAX) return -1;
  uint32_t addr=SLOT_ADDR(slot);
  const properties_t *old=get_properties(slot);
  properties_t *p=(properties_t *)spi_buffer;
  s21_meta_t *m=(s21_meta_t *)((uint8_t *)p+sizeof *p);
  _Static_assert(sizeof spi_buffer>=S21_SLOT_BYTES,"scratch size");
  if (old) memcpy(p,old,sizeof *p);
  else {
    /* Do not overwrite an unrecognized non-erased S11 header. */
    const properties_t *raw=(const properties_t *)addr;
#ifdef DT_FV3
    /* V3 only: this area is DipStick's own, but a slot that never held an S11 calibration still has the
       stock firmware's bytes in it (the stock image covered this flash). Clear the first 4 KB so the
       check below can pass. The F1 build does not define DT_FV3, so its image is unchanged. */
    if (raw->magic!=0xffffffffu && !flash2_erase(addr,0x1000)) return -1;
#endif
    if (raw->magic!=0xffffffffu) return -1;
    memset(p,0xff,sizeof *p);
  }
  memcpy(p->_cal_data[S21_TRACK],track,sizeof p->_cal_data[0]);
  memcpy(p->_cal_data[S21_ISO],iso,sizeof p->_cal_data[0]);
  if (old) p->checksum=checksum(p,offsetof(properties_t,checksum));
  *m=*meta; m->sum=s21_sum(p,m);
  /* Rows 3/4 and the original checksum live in the last two pages.
     Leave the first 4 KB of S11 untouched during S21-only saves. */
  _Static_assert(offsetof(properties_t,_cal_data)+3*sizeof p->_cal_data[0]>=0x1000,"S21 shares first pages");
  if (!flash2_erase(addr+0x1000,0x1000) || !flash2_write(addr+0x1000,(uint8_t *)p+0x1000,sizeof *p+sizeof *m-0x1000)) return -1;
  return s21_get(slot) && (!old || get_properties(slot)) ? 0 : -1;
}
/* Called by the original S11 save, only if an S21 record exists. */
static int s21_preserve_on_s11_save(int slot, const s21_meta_t *oldmeta) {
  uint32_t addr=SLOT_ADDR(slot);
  properties_t *p=(properties_t *)spi_buffer;
  s21_meta_t *m=(s21_meta_t *)((uint8_t *)p+sizeof *p);
  const properties_t *old=(const properties_t *)addr;
  memcpy(p,&current_props,sizeof *p);
  memcpy(p->_cal_data[S21_TRACK],old->_cal_data[S21_TRACK],2*sizeof p->_cal_data[0]);
  p->checksum=checksum(p,offsetof(properties_t,checksum));
  *m=*oldmeta;
  if (!flash2_erase(addr,S21_SLOT_BYTES) || !flash2_write(addr,p,sizeof *p+sizeof *m)) return -1;
  return s21_get(slot) && get_properties(slot) ? 0 : -1;
}
