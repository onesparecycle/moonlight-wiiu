// Observe real RGBA changes, including anti-aliased glyphs, on every screen.
// A long host-provided string may intentionally end in an ellipsis. All
// navigation, help, numbers and short titles must fit without truncation.
struct ink {
    int left, top, right, bottom;
    int sample_x, sample_y;
    unsigned char sample[4];
    char text[512];
};
static struct ink labels[100];
static int count, frames, checked;
static bool allow_long, quick_canvas;

static void start_frame(void) {
    pending_code=0;
    count=0;
    Font_BeginCanvas();
    assert(locked);
}

static void check_label(int x,int y,int size,int width,uint32_t color,const char *text) {
    assert(text && size>0 && width>0);
    if (!text[strspn(text," ")]) return;
    if (Font_TextWidth(size,text)>width && !(allow_long && strlen(text)>80)) {
        fprintf(stderr,"Clipped at %d,%d (%d px in %d px): %s\n",x,y,Font_TextWidth(size,text),width,text);
        abort();
    }
    assert(x>=0 && y>=0 && x<FONT_BUFFER_WIDTH && y<FONT_BUFFER_HEIGHT);
    int left=x-size, top=y-size*2, right=x+width+size, bottom=y+size;
    if (left<0) left=0;
    if (top<0) top=0;
    if (right>FONT_BUFFER_WIDTH) right=FONT_BUFFER_WIDTH;
    if (bottom>FONT_BUFFER_HEIGHT) bottom=FONT_BUFFER_HEIGHT;
    static unsigned char before[FONT_BUFFER_HEIGHT][PITCH][4];
    for (int j=top;j<bottom;j++)
        memcpy(before[j][left],pixels[j][left],4*(right-left));
    Font_Label(x,y,size,width,color,text);
    assert(count<(int)(sizeof labels/sizeof *labels));
    struct ink box={.left=right,.right=left,.top=bottom,.bottom=top};
    snprintf(box.text,sizeof box.text,"%s",text);
    int contrast=0;
    for (int j=top;j<bottom;j++) {
        if (!memcmp(before[j][left],pixels[j][left],4*(right-left))) continue;
        for (int i=left;i<right;i++) {
            if (!memcmp(before[j][i],pixels[j][i],4)) continue;
            if (i<box.left) box.left=i;
            if (i>box.right) box.right=i;
            if (j<box.top) box.top=j;
            if (j>box.bottom) box.bottom=j;
            int delta=0;
            for (int k=0;k<3;k++) delta+=abs(pixels[j][i][k]-before[j][i][k]);
            if (delta>contrast) {
                contrast=delta;
                box.sample_x=i; box.sample_y=j;
                memcpy(box.sample,pixels[j][i],4);
            }
        }
    }
    if (contrast<90 || box.left<32 || box.right>=1248 || box.top<24 || box.bottom>=696) {
        fprintf(stderr,"Invisible or unsafe label at %d,%d: %s\n",x,y,text);
        abort();
    }
    for (int i=0;i<count;i++) {
        struct ink *b=&labels[i];
        if (b->left<=box.right && box.left<=b->right && b->top<=box.bottom && box.top<=b->bottom) {
            fprintf(stderr,"Overlapping labels: %s and %s\n",b->text,text);
            abort();
        }
    }
    labels[count++]=box;
    checked++;
}

static void finish_frame(void) {
    assert(count>=4);
    for (int i=0;i<count;i++) {
        struct ink *b=&labels[i];
        assert(!memcmp(b->sample,pixels[b->sample_y][b->sample_x],4));
    }
    for (int y=0;y<FONT_BUFFER_HEIGHT;y++) {
        int alpha = quick_canvas ? 0 : 255;
        assert(pixels[y][0][3]==alpha && pixels[y][FONT_BUFFER_WIDTH-1][3]==alpha);
        for (int x=FONT_BUFFER_WIDTH;x<PITCH;x++) assert(pixels[y][x][3]==0);
    }
    Font_EndCanvas();
    assert(!locked);
    frames++;
}

static bool visible(const char *text) {
    for (int i=0;i<count;i++) if (!strcmp(text,labels[i].text)) return true;
    return false;
}
