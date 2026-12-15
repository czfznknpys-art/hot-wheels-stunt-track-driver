#include "models.h"
#include <math.h>
#include <string.h>

/* Original scan converter rounds endpoints once per span.  The running
   edge values stay in x87 registers for an entire band of scanlines. */
typedef struct {double x,u,v,dx,du,dv;} Edge;
typedef struct {int x,y,u,v;} Vertex;

static void step(Edge *e,int n)
{
    e->x+=n*e->dx;
    e->u+=n*e->du;
    e->v+=n*e->dv;
}

static void store_edge(Edge *e)
{
    e->x=(float)e->x;
    e->u=(float)e->u;
    e->v=(float)e->v;
}

static int32_t fixed(double d)
{
    double r=nearbyint(d);
    return r<INT32_MIN || r>INT32_MAX ? INT32_MIN : (int32_t)r;
}

/* 4356be: 16.16 UVs. The loop increments the screen pointer after
   sampling and advances the UV pair after the sample. */
static void textured_span(uint8_t *row,int width,const Model *m,
                          const Edge *left,const Edge *right,
                          const uint8_t *shade,int mode)
{
    int a=fixed(left->x-0.5),b=fixed(right->x-0.5);
    int count=b-a+1;
    if(count<=1 || b<0 || a>=width) return;
    int32_t u=fixed(left->u*65536),v=fixed(left->v*65536);
    int32_t du=fixed((right->u*65536-u)/count);
    int32_t dv=fixed((right->v*65536-v)/count);
    if(a<0) {
        u=(int32_t)((uint32_t)u-(uint32_t)du*a);
        v=(int32_t)((uint32_t)v-(uint32_t)dv*a);
        a=0;
    }
    if(b>=width) b=width-1;
    for(int x=a;x<b;++x) {
        unsigned address=(((uint32_t)v>>16)<<8)|((uint32_t)u>>16);
        if(address<m->bytes) {
            uint8_t color=m->pixels[address];
            if(color) row[x]=shade ? shade[mode?row[x]:color]:color;
        }
        u=(int32_t)((uint32_t)u+du);
        v=(int32_t)((uint32_t)v+dv);
        if(u<0) u=du=0;
        if(v<0) v=dv=0;
    }
}

static void solid_span(uint8_t *row,int width,int a,int b,uint8_t color,
                       const uint8_t *shade,int mode)
{
    if(a<0) a=0;
    if(b>=width) b=width-1;
    if(a>b) return;
    if(shade && mode) {
        for(int x=a;x<=b;x++) row[x]=shade[row[x]];
    } else memset(row+a,shade?shade[color]:color,(size_t)(b-a+1));
}

static void band(ModelSurface *s,const Model *m,int y,int stop,Edge *l,Edge *r,
                 uint8_t color,const uint8_t *shade,int mode)
{
    if(stop>s->height) stop=s->height;
    if(m && y<0) {
        int skip=stop<0?stop-y:-y;
        step(l,skip);
        step(r,skip);
        store_edge(l);
        store_edge(r);
        y+=skip;
    }
    for(;y<stop;y++) {
        if(y>=0) {
            uint8_t *row=s->pixels+(size_t)y*s->width;
            if(m) textured_span(row,s->width,m,l,r,shade,mode);
            else solid_span(row,s->width,(int)l->x,(int)r->x,color,shade,mode);
        }
        step(l,1);
        step(r,1);
        if(!m) {store_edge(l); store_edge(r);}
    }
    store_edge(l);
    store_edge(r);
}

static Edge edge(Vertex p,Vertex q,int inclusive)
{
    float n=(float)(q.y-p.y+inclusive);
    return (Edge){p.x,p.u,p.v,(q.x-p.x)/n,(q.u-p.u)/n,(q.v-p.v)/n};
}

static void triangle(ModelSurface *s,const Face *f,const Model *m,
                     const uint8_t *shade,int mode)
{
    Vertex p[3];
    for(int i=0;i<3;i++) {
        p[i]=(Vertex){f->current[0][i],f->current[1][i],
                     (int16_t)f->uv[0][i],(int16_t)f->uv[1][i]};
        for(int j=i;j>0;j--) {
            Vertex a=p[j-1],b=p[j];
            if(a.y<b.y || (a.y==b.y && a.x<=b.x)) break;
            p[j-1]=b;
            p[j]=a;
        }
    }
    Vertex a=p[0],b=p[1],c=p[2];
    if(a.y==c.y || (a.x==b.x && b.x==c.x)) return;
    Edge l,r;
    int end=c.y+(m!=NULL);
    if(a.y==b.y) {
        l=edge(a,c,m!=NULL);
        r=edge(b,c,m!=NULL);
    } else if(b.y==c.y) {
        l=edge(a,b,m!=NULL);
        r=edge(a,c,m!=NULL);
    } else {
        int mid_left=(double)(b.x-a.x)*(c.y-a.y)<(double)(c.x-a.x)*(b.y-a.y);
        Edge partial=edge(a,b,0),full=edge(a,c,m!=NULL);
        l=mid_left?partial:full;
        r=mid_left?full:partial;
        band(s,m,a.y,b.y,&l,&r,f->color,shade,mode);
        if(b.y>=s->height) return;
        Edge *e=mid_left?&l:&r;
        e->u=b.u;
        e->v=b.v;
        double inv=1.0/(end-b.y);
        e->dx=m?(float)((c.x-e->x)*inv):(float)((c.x-e->x)/(end-b.y));
        e->du=(float)((c.u-b.u)*inv);
        e->dv=(float)((c.v-b.v)*inv);
        a.y=b.y;
    }
    band(s,m,a.y,end,&l,&r,f->color,shade,mode);
}

/* 432ccc follows the two chains around a four-corner polygon.
   A completed edge restarts exactly at its endpoint, while the other
   edge keeps the accumulated coordinates from the previous band. */
static void aim(Edge *e,Vertex to,int y)
{
    int n=to.y-y+1;
    e->dx=n?(float)((to.x-e->x)/n):0;
    e->du=n?(float)((to.u-e->u)/n):0;
    e->dv=n?(float)((to.v-e->v)/n):0;
}

static void quad(ModelSurface *s,const Face *f,const Model *m,
                 const uint8_t *shade,int mode)
{
    Vertex p[4];
    int first=0,max_y=-32769;
    for(int i=0;i<4;i++) {
        p[i]=(Vertex){f->current[0][i],f->current[1][i],
            (int16_t)f->uv[0][i],(int16_t)f->uv[1][i]};
        if(p[i].y<p[first].y || (p[i].y==p[first].y && p[i].x<=p[first].x)) first=i;
        if(p[i].y>max_y) max_y=p[i].y;
    }
    Vertex v=p[first];
    int top=0,bottom=0;
    for(int i=0;i<4;i++) {
        top+=p[i].y==v.y;
        bottom+=p[i].y==max_y;
    }
    if(top>2 || bottom>2) return;
    int dir=p[(first+1)&3].x<p[(first+3)&3].x?1:3;
    int left=(first+dir)&3,right=(first+4-dir)&3;
    int ly=v.y,ry=v.y;
    Edge a={v.x,v.u,v.v,0,0,0},b=a;
    for(int pass=0;pass<4;pass++) {
        int yl=p[left].y,yr=p[right].y;
        int stop=yl<yr?yl:yr;
        int rows=stop-(yr<yl?ry:ly)+1;
        if(rows>0) {
            aim(&a,p[left],ly);
            aim(&b,p[right],ry);
            if(rows>s->height-ly) rows=s->height-ly;
            if(rows>0) band(s,m,ly,ly+rows,&a,&b,f->color,shade,mode);
            ly+=rows;
            ry+=rows;
        }
        if(stop>=max_y) break;
        if(yl<=yr) {
            v=p[left];
            a=(Edge){v.x,v.u,v.v,0,0,0};
            ly=v.y;
            left=(left+dir)&3;
        }
        if(yr<=yl) {
            v=p[right];
            b=(Edge){v.x,v.u,v.v,0,0,0};
            ry=v.y;
            right=(right+4-dir)&3;
        }
    }
}

void raster_face(void *context,const Face *face,int textured,const uint8_t *shade,int mode)
{
    ModelSurface *s=context;
    if(!s || !face || !s->pixels || s->width<1 || s->height<1) return;
    if(((face->flags&7)!=3 && (!textured || (face->flags&7)!=4)) || (textured && (!s->bank || face->texture>=256 ||
            !s->bank->slots[face->texture].pixels))) {
        s->unsupported++;
        return;
    }
    if((face->flags&7)==4) quad(s,face,&s->bank->slots[face->texture],shade,mode);
    else triangle(s,face,textured?&s->bank->slots[face->texture]:NULL,shade,mode);
}
