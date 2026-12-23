// SPDX-License-Identifier: GPL-3.0-or-later
#include "picture.h"
#include <stdlib.h>
#include <string.h>

#define WUFFS_IMPLEMENTATION
#define WUFFS_CONFIG__STATIC_FUNCTIONS
#define WUFFS_CONFIG__MODULES
#define WUFFS_CONFIG__MODULE__BASE
#define WUFFS_CONFIG__MODULE__JPEG
#define WUFFS_CONFIG__MODULE__PNG
#define WUFFS_CONFIG__MODULE__CRC32
#define WUFFS_CONFIG__MODULE__ADLER32
#define WUFFS_CONFIG__MODULE__ZLIB
#define WUFFS_CONFIG__MODULE__DEFLATE
#define WUFFS_CONFIG__DST_PIXEL_FORMAT__ENABLE_ALLOWLIST
#define WUFFS_CONFIG__DST_PIXEL_FORMAT__ALLOW_BGRA_NONPREMUL
#include "wuffs-v0.4.c"

// Average source pixels in premultiplied colour space. The output has a
// fixed upper bound, independent of the source dimensions or compression.
static Picture *thumbnail(const uint8_t *src, unsigned w, unsigned h)
{
    unsigned edge=w>h?w:h;
    unsigned dw=edge>IMAGE_EDGE ? (w*IMAGE_EDGE+edge/2)/edge : w;
    unsigned dh=edge>IMAGE_EDGE ? (h*IMAGE_EDGE+edge/2)/edge : h;
    if (!dw || !dh) return NULL;
    Picture *p=malloc(sizeof(*p)+4*dw*dh);
    if (!p) return NULL;
    p->width=dw;
    p->height=dh;
    p->source_width=w;
    p->source_height=h;
    uint8_t *out=p->pixels;
    if (dw==w && dh==h) {
        memcpy(out,src,4*w*h);
        return p;
    }
    for (unsigned y=0;y<dh;++y) {
        unsigned y0=y*h/dh, y1=(y+1)*h/dh;
        for (unsigned x=0;x<dw;++x) {
            unsigned x0=x*w/dw, x1=(x+1)*w/dw;
            unsigned sum[4]={0};
            for (unsigned j=y0;j<y1;++j) {
                const uint8_t *s=src+4*(j*w+x0);
                for (unsigned i=x0;i<x1;++i,s+=4) {
                    for (int k=0;k<3;++k) sum[k]+=s[k]*s[3];
                    sum[3]+=s[3];
                }
            }
            for (int k=0;k<3;++k) *out++=sum[3] ? sum[k]/sum[3] : 0;
            *out++=sum[3]/((x1-x0)*(y1-y0));
        }
    }
    return p;
}

Picture *decode_picture(const void *data, size_t length)
{
    if (!data || length<8 || length>IMAGE_BYTES) return NULL;
    wuffs_base__image_decoder *dec=NULL;
    if (!memcmp(data,"\x89PNG\r\n\x1a\n",8))
        dec=wuffs_png__decoder__alloc_as__wuffs_base__image_decoder();
    else if (!memcmp(data,"\xff\xd8\xff",3))
        dec=wuffs_jpeg__decoder__alloc_as__wuffs_base__image_decoder();
    if (!dec) return NULL;

    Picture *result=NULL;
    uint8_t *pixels=NULL, *work=NULL;
    wuffs_base__io_buffer in=wuffs_base__ptr_u8__reader((uint8_t*)data,length,true);
    wuffs_base__image_config ic=wuffs_base__null_image_config();
    if (wuffs_base__image_decoder__decode_image_config(dec,&ic,&in).repr) goto done;
    uint32_t w=wuffs_base__pixel_config__width(&ic.pixcfg), h=wuffs_base__pixel_config__height(&ic.pixcfg);
    if (!w || !h || w>4096 || h>4096 || w*h>1024*1024) goto done;
    uint64_t need=wuffs_base__image_decoder__workbuf_len(dec).max_incl;
    if (need>3*1024*1024) goto done;
    work=malloc(need ? (size_t)need : 1);
    pixels=calloc(w*h,4);
    if (!work || !pixels) goto done;
    wuffs_base__pixel_config fmt=wuffs_base__null_pixel_config();
    wuffs_base__pixel_config__set(&fmt,WUFFS_BASE__PIXEL_FORMAT__BGRA_NONPREMUL,
                                  WUFFS_BASE__PIXEL_SUBSAMPLING__NONE,w,h);
    wuffs_base__pixel_buffer buf=wuffs_base__null_pixel_buffer();
    if (wuffs_base__pixel_buffer__set_from_slice(&buf,&fmt,wuffs_base__make_slice_u8(pixels,4*w*h)).repr) goto done;
    if (wuffs_base__image_decoder__decode_frame(dec,&buf,&in,WUFFS_BASE__PIXEL_BLEND__SRC,
                                               wuffs_base__make_slice_u8(work,need),NULL).repr) goto done;
    result=thumbnail(pixels,w,h);
done:
    free(work);
    free(pixels);
    free(dec);
    return result;
}
