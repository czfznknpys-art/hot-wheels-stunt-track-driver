#pragma once
/* SDL events use window points, whereas the renderer uses drawable pixels. */
static SDL_Rect desktop_view(int w,int h,int movie){
    SDL_Rect v={0,0,w,h};
    if(movie)return v;
    if(w*3>h*4)v.w=h*4/3;
    else v.h=w*3/4;
    v.x=(w-v.w)/2;v.y=(h-v.h)/2;
    return v;
}
static int view_point(SDL_Rect v,int *x,int *y){
    if(v.w<=0 || v.h<=0)return 0;
    *x=*x<v.x?-1:(*x-v.x)*WIDTH/v.w;
    *y=*y<v.y?-1:(*y-v.y)*HEIGHT/v.h;
    return *x>=0 && *x<WIDTH && *y>=0 && *y<HEIGHT;
}
