/* Draw all surfaces in the same local space, including the badge.
 * Dim the material with distance so the background cannot show through
 * a solid tile. Only the departing tiles fade out. */
typedef struct nest_mesh {
    nest_card card;
    acr_vtx v[768];
    int count;
    uint8_t alpha;
} nest_mesh;

static acr_vtx nest_vertex(const nest_mesh *m,float x,float y,unsigned rgb) {
    const nest_point pt=nest_project(&m->card,x,y);
    const float light=m->card.alpha;
    return (acr_vtx){pt.x,pt.y,0,(uint8_t)((rgb>>16)*light),
        (uint8_t)(((rgb>>8)&255)*light),(uint8_t)((rgb&255)*light),m->alpha,0,0};
}

static void nest_face(nest_mesh *m,acr_vtx a,acr_vtx b,acr_vtx c,acr_vtx d) {
    if (m->count+6>768) {
        acr_render_tris(m->v,m->count,0);
        m->count=0;
    }
    acr_vtx *v=m->v+m->count;
    v[0]=a; v[1]=b; v[2]=c; v[3]=a; v[4]=c; v[5]=d;
    m->count+=6;
}

/* A horizontal band, optionally slanted at either end. */
static void nest_band(nest_mesh *m,float y0,float y1,float l0,float r0,float l1,float r1,
                      unsigned top,unsigned bottom) {
    nest_face(m,nest_vertex(m,l0,y0,top),nest_vertex(m,r0,y0,top),
                nest_vertex(m,r1,y1,bottom),nest_vertex(m,l1,y1,bottom));
}

static void nest_gear(nest_mesh *m,float x,float y,float radius) {
    acr_vtx last[2]={{0}};
    for (int i=0;i<=48;++i) {
        const float angle=i*(6.28318530718f/48);
        const float dx=radius*cosf(angle), dy=radius*sinf(angle);
        const float r=i%6<3 ? 1.f : 0.74f;
        const unsigned l=(unsigned)(202-48*sinf(angle));
        const acr_vtx outer=nest_vertex(m,x+dx*r,y+dy*r,l*0x010101+4);
        const acr_vtx inner=nest_vertex(m,x+dx*0.38f,y+dy*0.38f,(l-26)*0x010101+8);
        if (i) nest_face(m,last[0],outer,inner,last[1]);
        last[0]=outer; last[1]=inner;
    }
}

static void nest_tile(nest_card p,float left,float fade) {
    static const unsigned tint[NEST_COUNT]={
        0x37899a,0x995b9a,0x27925d,0x7336c4,0x275ece,
        0xc18225,0xcb3426,0x359faf,0x8a2ace
    };
    p.x+=left;
    nest_mesh mesh, *m=&mesh;
    m->card=p;
    m->count=0;
    m->alpha=(uint8_t)(255*fade);
    const unsigned color=tint[p.col], dark=(color&0xfcfcfc)>>2;
    const unsigned white=0xf4f4fc, silver=0x9297a9;
    nest_band(m,0,96,0,160,0,160,0x9398ad,0x1b1d28);
    nest_band(m,1,58,1,159,1,159,dark,color);
    nest_band(m,58,95,1,159,1,159,color,dark);
    nest_band(m,1,95,31,38,1,8,white,silver);
    nest_band(m,1,95,42,44,12,14,silver,white);
    switch (p.col) {
    case X_GARAGE:
    case X_SYSTEM:
        nest_gear(m,82,54,41);
        if (p.col==X_GARAGE) nest_gear(m,132,24,23);
        else nest_gear(m,82,54,15);
        break;
    case X_ARENA:
    case NEST_EX:
        nest_band(m,4,94,81,106,26,53,white,silver);
        nest_band(m,4,94,81,106,132,158,white,silver);
        nest_band(m,60,75,62,121,55,128,silver,white);
        if (p.col==NEST_EX) nest_band(m,5,39,118,153,136,136,white,silver);
        break;
    case X_MAIL:
        nest_band(m,19,79,34,149,34,149,white,silver);
        nest_band(m,20,62,34,149,91,91,dark,dark);
        nest_band(m,19,56,34,149,91,91,white,silver);
        if (mail_unread()) nest_band(m,49,69,81,101,81,101,0xffee76,0xf38b29);
        break;
    case X_DATA:
        nest_band(m,7,23,49,116,49,132,white,silver);
        nest_band(m,23,88,49,132,49,132,silver,white);
        nest_band(m,7,35,69,108,69,108,dark,color);
        nest_band(m,49,88,60,121,60,121,color,dark);
        nest_band(m,54,86,66,115,66,115,white,silver);
        break;
    case X_SHOP:
        nest_band(m,12,35,73,113,52,134,white,silver);
        nest_band(m,19,35,77,109,65,121,dark,color);
        nest_band(m,34,85,32,152,50,134,white,silver);
        for (int i=0;i<5;++i) nest_band(m,47,74,56+16*i,63+16*i,58+15*i,65+15*i,color,dark);
        break;
    case X_VERSUS:
        nest_band(m,8,87,39,62,124,147,white,silver);
        nest_band(m,8,87,124,147,39,62,silver,white);
        break;
    case X_MISSION:
        nest_band(m,10,86,56,131,56,131,white,silver);
        nest_band(m,4,19,77,110,77,110,silver,dark);
        for (int i=0;i<4;++i) nest_band(m,28+13*i,34+13*i,67,120,67,120,dark,color);
        break;
    }
    acr_render_tris(m->v,m->count,0);
}

static void nest_field(float hud_w) {
    acr_hud_rect(0,0,hud_w,480,15,15,19,255,1);
    for (int y=0;y<480;y+=30) {
        for (float x=-60*(y/30%2);x<hud_w;x+=120) {
            acr_hud_rect(x+3,y+2,114,25,27,28,34,255,1);
            acr_hud_rect(x+8,y+6,104,17,17,18,22,255,1);
            acr_hud_line(x+13,y+10,x+98,y+10,37,37,43,255);
            acr_hud_line(x+13,y+14,x+98,y+14,32,32,38,255);
        }
    }
}

void garage_draw_arena_header(float hud_w, int sub) {
    const float left=(hud_w-640)*0.5f;
    nest_field(hud_w);
    nest_card cards[NEST_COUNT];
    nest_layout(cards,(float)nest_slot(X_ARENA),X_ARENA,NEST_DOCK_MS);
    nest_card badge=cards[NEST_COUNT-1];
    badge.alpha=0.44f;
    nest_tile(badge,left,1);
    const char *title=sub ? "SUB-ARENA" : "ARENA";
    acr_hud_text_size(left+94,52,title,22,0,0,0,255);
    acr_hud_text_size(left+92,50,title,22,255,250,241,255);
    acr_hud_rect(left+52,76,252,3,237,110,43,255,1);
}

static void nest_draw(garage_ui *ui,float hud_w,int elapsed) {
    const int col=ui->xmb_col;
    const float left=(hud_w-640)*0.5f, target=(float)nest_slot(col);
    const char *title=col==NEST_EX ? "EX ARENA" : k_col_name[col];
    int remaining=elapsed;
    ui->xmb_pos=nest_turn(ui->xmb_pos,target,&remaining);
    /* Finish rotation before carrying the foreground tile into the header. */
    if (ui->xmb_pos==target) ui->nest_ms=nest_advance(ui->nest_ms,ui->nest_open,remaining);
    const int docked=ui->nest_ms==NEST_DOCK_MS;
    nest_field(hud_w);
    nest_card cards[NEST_COUNT];
    nest_layout(cards,ui->xmb_pos,col,ui->nest_ms);
    const float t=(float)ui->nest_ms/NEST_DOCK_MS;
    for (int i=0;i<NEST_COUNT;++i)
        if (cards[i].alpha>0) {
            if (cards[i].col==col) cards[i].alpha*=1-0.56f*t;
            nest_tile(cards[i],left,cards[i].col==col ? 1 : 1-t);
        }
    const float text_w=(float)SDL_strlen(title)*22;
    const float rule=fmaxf(218,text_w+24);
    const float dock=t*t*(3-2*t);
    const float tx=left+(320-text_w/2)*(1-dock)+92*dock, ty=181-131*dock;
    acr_hud_text_size(tx+2,ty+2,title,22,0,0,0,255);
    acr_hud_text_size(tx,ty,title,22,255,250,241,255);
    acr_hud_rect(tx+(text_w-rule)/2,ty+26,rule,3,237,110,43,255,1);
    if (!ui->nest_ms && ui->xmb_pos==target) {
        for (int dir=-1;dir<=1;dir+=2) {
            const float x=left+320+dir*90;
            const acr_vtx arrow[]={
                {x,296,0,227,136,64,255,0,0},
                {x+dir*15,311,0,255,184,92,255,0,0},
                {x,326,0,144,67,31,255,0,0}
            };
            acr_render_tris(arrow,3,0);
        }
    }
    if (docked) {
        const int n=col_items(col);
        if (ui->xmb_row>=n) ui->xmb_row=n-1;
        const int garage=col==X_GARAGE;
        const float x=left+NEST_ROW_X, w=garage ? NEST_ROW_W : 532;
        const int step=nest_row_height(n);
        if (garage) ui_nest_frame(left+NEST_AC_X-2,NEST_AC_Y-2,NEST_AC_W+4,NEST_AC_H+4,0);
        for (int j=0;j<n;++j) {
            const int id=col_item(col,j), on=j==ui->xmb_row, available=item_available(id);
            const char *label=menu_name(id);
            const float y=NEST_ROW_Y+j*step, ind=indent_of(id)*14;
            const float len=(float)SDL_strlen(label);
            const float size=fminf(16,(w-30-ind)/fmaxf(1,len));
            ui_nest_frame(x,y,w,step,on);
            const int dim=is_heading(id)||!available;
            const float tx=x+14+ind, ty=y+(step-size)*0.5f;
            acr_hud_text_size(tx+1,ty+2,label,size,0,0,0,255);
            acr_hud_text_size(tx,ty,label,size,dim?166:255,dim?169:250,dim?190:241,255);
            if (!available)
                acr_hud_line(tx,y+step/2,tx+len*size,y+step/2,190,174,170,255);
        }
        const int id=col_item(col,ui->xmb_row);
        if (ui->xmb_hold_ms<1500) ui->xmb_hold_ms+=elapsed;
        if (ui->xmb_hold_ms>=1500) {
            for (int l=0;l<2;++l) {
                const char *info=id==M_P2_SCREEN || id==M_P2_SOUND ?
                    g_out_info[id==M_P2_SOUND][l] : k_menu_info[id][l];
                if (info && *info) acr_hud_text_size(left+76,408+14*l,info,9,172,187,222,255);
            }
        }
    }
    if (g_unsaved) acr_hud_text_size(left+486,26,"NOT SAVED",10,255,184,92,255);
    if (ui->message_ms>0) {
        ui->message_ms-=elapsed;
        acr_hud_text_size(left+32,444,ui->message,8,255,214,140,255);
    } else if (mail_unread()) {
        acr_hud_text_size(left+52,444,"NEW MAIL",10,255,200,96,255);
    }
}
