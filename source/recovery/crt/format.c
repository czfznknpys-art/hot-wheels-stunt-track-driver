#include "streams.h"
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <limits.h>

const char *crt_format_flags(const char *,uint8_t *,char *);
void crt_store_char(char **,uint32_t *,int);
void crt_fixed(char *, int32_t, int *);
void crt_hex(uint32_t,char *,unsigned);
void crt_upper(uint8_t *);

typedef struct {
    int width, precision;
    uint8_t flags;
    char pad, conversion;
} Field;

static int decimal_field(const char **s)
{
    uint32_t value = 0;
    while (**s >= '0' && **s <= '9') {
        value = value * 10u + (**s - '0');
        ++*s;
    }
    return (int32_t)value;
}

const char *crt_output_spec(const char *s, Field *f, va_list *ap)
{
    f->pad = ' ';
    s = crt_format_flags(s,&f->flags,&f->pad);
    if (*s == '*') {
        ++s;
        f->width = va_arg(*ap,int);
        if (f->width < 0) {
            f->flags |= 8;
            f->width = (int32_t)(0u - (uint32_t)f->width);
        }
    } else f->width = decimal_field(&s);
    f->precision = -1;
    if (*s == '.') {
        ++s;
        if (*s == '*') {
            ++s;
            f->precision = va_arg(*ap,int);
            if (f->precision < 0) f->precision = -1;
        } else f->precision = decimal_field(&s);
    }
    switch (*s) {
    case 'h': f->flags |= 16; ++s; break;
    case 'w': case 'l': f->flags |= 32; ++s; break;
    case 'N': case 'L': f->flags |= 64; ++s; break;
    case 'F': f->flags |= 128; ++s; break;
    }
    f->conversion = *s;
    return *s ? s + 1 : s;
}

int crt_float_text(char *buf,size_t size,char conversion,int precision,double number)
{
    char pattern[] = "%.*f";
    pattern[3] = conversion;
    return snprintf(buf,size,pattern,precision,number);
}

typedef struct {
    char buf[512], prefix[3];
    const char *text;
    int length, zeros, stride;
} Rendered;

int crt_render(Field *f,Rendered *r,va_list *ap)
{
    char kind = f->conversion;
    char *buf = r->buf;
    int precision = f->precision;
    r->text = buf;
    r->prefix[0] = 0;
    r->zeros = 0;
    r->stride = 1;
    if (kind == 's' || kind == 'S') {
        size_t length = 0;
        if (f->flags & 32) {
            /* Watcom emits only the low byte of each 16-bit code unit. */
            const uint16_t *p = va_arg(*ap,const uint16_t *);
            if (p) {
                if (kind == 'S') length = *p++;
                else while ((precision < 0 || length < (unsigned)precision) && p[length]) ++length;
                r->text = (const char *)p;
            }
            r->stride = 2;
        } else {
            const char *p = va_arg(*ap,const char *);
            if (!p) p = "";
            if (kind == 'S') {
                length = (unsigned char)*p;
                if (length) ++p;
            } else while ((precision < 0 || length < (unsigned)precision) && p[length]) ++length;
            r->text = p;
        }
        if (precision >= 0 && length > (unsigned)precision) length = precision;
        r->length = (int)length;
    } else if (kind == 'c') {
        buf[0] = (char)va_arg(*ap,int);
        r->length = 1;
    } else if (strchr("xXoudi",kind)) {
        int is_signed = kind == 'd' || kind == 'i';
        uint32_t n;
        if (is_signed) {
            int32_t v = va_arg(*ap,int);
            if (f->flags & 16) v = (int16_t)v;
            n = v < 0 ? 0u - (uint32_t)v : (uint32_t)v;
            if (v < 0) strcpy(r->prefix,"-");
            else if (f->flags & 4) strcpy(r->prefix,"+");
            else if (f->flags & 2) strcpy(r->prefix," ");
        } else {
            n = va_arg(*ap,unsigned);
            if (f->flags & 16) n = (uint16_t)n;
        }
        if (precision >= 0) f->pad = ' ';
        unsigned radix = kind == 'o' ? 8 : (kind == 'x' || kind == 'X') ? 16 : 10;
        if ((f->flags & 1) && n && radix == 16)
            strcpy(r->prefix,kind == 'x' ? "0x" : "0X");
        const char *digits = kind == 'X' ? "0123456789ABCDEF" : "0123456789abcdef";
        char *end = buf + sizeof(r->buf), *p = end;
        if (n || precision != 0) {
            do {
                *--p = digits[n % radix];
                n /= radix;
            } while (n);
        }
        if ((f->flags & 1) && radix == 8) *--p = '0';
        r->text = p;
        r->length = (int)(end - p);
        if (precision > r->length) r->zeros = precision - r->length;
    } else if (kind == 'p' || kind == 'P') {
        /* Flat 32-bit guest pointer, supplied as a guest address. */
        if (f->flags & 128) return -1;
        crt_hex(va_arg(*ap,unsigned),buf,8);
        if (kind == 'P') crt_upper((uint8_t *)buf);
        r->length = 8;
    } else if (strchr("fegEG",kind)) {
        if (kind == 'f' && (f->flags & 16)) {
            if (precision > 490) return -1;
            crt_fixed(buf,va_arg(*ap,int),&precision);
        } else {
            int len = crt_float_text(buf,sizeof(r->buf),kind,precision,va_arg(*ap,double));
            if (len < 0 || (size_t)len >= sizeof(r->buf)) return -1;
        }
        if (*buf == '-') {
            ++r->text;
            strcpy(r->prefix,"-");
        } else if (f->flags & 4) strcpy(r->prefix,"+");
        else if (f->flags & 2) strcpy(r->prefix," ");
        r->length = (int)strlen(r->text);
    } else {
        f->width = 0;
        buf[0] = kind;
        r->length = 1;
    }
    return 0;
}

int crt_vformat(char *dst,const char *format,va_list *ap)
{
    uint32_t count = 0;
    while (*format) {
        if (*format != '%') {
            crt_store_char(&dst,&count,*format++);
            continue;
        }
        Field f;
        format = crt_output_spec(format+1,&f,ap);
        if (!f.conversion) break;
        if (f.conversion == 'n') {
            *va_arg(*ap,int *) = (int)count;
            continue;
        }
        Rendered r;
        if (crt_render(&f,&r,ap)) return -1;
        int64_t gap = (int64_t)f.width - r.length - r.zeros - (int)strlen(r.prefix);
        if (!(f.flags & 8) && f.pad == ' ')
            while (gap > 0) { crt_store_char(&dst,&count,' '); --gap; }
        for (const char *p = r.prefix; *p; ++p) crt_store_char(&dst,&count,*p);
        for (int i = 0; i < r.zeros; i++) crt_store_char(&dst,&count,'0');
        if (!(f.flags & 8))
            while (gap > 0) { crt_store_char(&dst,&count,f.pad); --gap; }
        for (int i=0; i<r.length; ++i) crt_store_char(&dst,&count,r.text[(size_t)i * r.stride]);
        while (gap > 0) { crt_store_char(&dst,&count,' '); --gap; }
    }
    return (int)count;
}

int crt_format(char *dst,const char *format,...)
{
    va_list ap;
    va_start(ap,format);
    int n = crt_vformat(dst,format,&ap);
    va_end(ap);
    if (n >= 0) dst[n] = 0;
    return n;
}

const char *crt_input_spec(const char *s,CrtScan *scan)
{
    scan->mode = (scan->mode & 2) | 1;
    if (*s == '*') {
        scan->mode &= ~1;
        ++s;
    }
    scan->width = (*s >= '0' && *s <= '9') ? decimal_field(&s) : -1;
    if (*s == 'N' || *s == 'F') {
        scan->mode |= *s == 'N' ? 8 : 4;
        ++s;
    }
    switch (*s) {
    case 'h': scan->mode |= 16; ++s; break;
    case 'w': case 'l': scan->mode |= 32; ++s; break;
    case 'L': scan->mode |= 64; ++s; break;
    }
    return s;
}

static void scan_count(void *out,unsigned mode,int count)
{
    if (mode & 16) {
        uint16_t word = (uint16_t)count;
        memcpy(out,&word,sizeof(word));
    } else memcpy(out,&count,sizeof(count));
}

/* Further conversions use the number and set parsers outside this range. */
typedef int (*CrtConversion)(CrtScan *,char,const char **,void *);
int crt_scan_dispatch(CrtScan *scan,const char *format,void **args,CrtConversion convert)
{
    int matches = 0, consumed = 0;
    scan->mode &= ~2;
    while (*format) {
        int ch = (uint8_t)*format++;
        if (strchr(" \t\n\r\f\v",ch)) {
            consumed += crt_spaces(scan);
        } else if (ch != '%' || *format == '%') {
            if (ch == '%') ++format;
            int actual = crt_next(scan);
            if (actual != ch) {
                if (!(scan->mode & 2)) crt_return(actual,scan);
                break;
            }
            ++consumed;
        } else {
            format = crt_input_spec(format,scan);
            if (!*format) break;
            char type = *format++;
            if (!strchr("csn[diopxXufegEG",type)) continue;
            void *out = (scan->mode & 1) ? *args++ : NULL;
            if (type == 'n') {
                if (out) scan_count(out,scan->mode,consumed);
                continue;
            }
            int n;
            if (type == 'c') n = crt_chars(scan,out);
            else if (type == 's') n = crt_token(scan,out);
            else if (convert) n = convert(scan,type,&format,out);
            else break;
            if (n <= 0) break;
            consumed += n;
            if (scan->mode & 1) ++matches;
        }
        if (scan->mode & 2) {
            if (*format == '%' && *crt_input_spec(format+1,scan) == 'n' && (scan->mode & 1))
                scan_count(*args,scan->mode,consumed);
            break;
        }
    }
    return !matches && (scan->mode & 2) ? -1 : matches;
}

int crt_vscan(CrtStreams *s, CrtFile *file, const char *fmt, void **args,CrtConversion convert)
{
    CrtScan scan = {crt_file_get,crt_file_unget,file,-1,0,s};
    return crt_scan_dispatch(&scan,fmt,args,convert);
}

int crt_scan(CrtStreams *s, CrtFile *file, const char *fmt, void **args)
{
    return crt_vscan(s,file,fmt,args,NULL);
}
