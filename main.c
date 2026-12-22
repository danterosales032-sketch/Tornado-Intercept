#include <3ds.h>
#include <citro2d.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define MPH 0.447f
#define R 25.0f   /* radio del nucleo (m) */

typedef struct { float x[3], y[3], d; u32 c; } Tri;
static Tri tris[1600];
static int nt;

static float px, pz, h, speed, tx, tz, th, vmax, rec, t, shake;
static float sx[3], sz[3];
static int ef, probes, hit[3], anchored, state;
static float cx, cz, ch, camy = 5;
static float fx, fz, fh, tu, spark, timer, repair, piv;
static float bx, bz, bh, inside;
static int down5[5];
static int foot, door, broken, spikes, view;
static const char *msg = "";

static void reset(void) {
    px = pz = h = speed = rec = t = 0;
    probes = anchored = state = 0;
    inside = 0; for (int i = 0; i < 5; i++) down5[i] = 0;
    foot = door = broken = view = 0; spikes = 1;
    tu = spark = repair = 0; timer = 3; msg = "";
    ef = 3 + rand() % 3;
    vmax = ef == 3 ? 136 + rand() % 30 : ef == 4 ? 166 + rand() % 35 : 201 + rand() % 200;
    tx = (rand() % 200) - 100; tz = 500; th = 3.14f;
    for (int i = 0; i < 3; i++) hit[i] = 0;
}

/* mundo -> pantalla; devuelve profundidad */
static float proj(float x, float y, float z, float *ox, float *oy) {
    float dx = x - cx, dz = z - cz;
    float rx = dx * cosf(ch) - dz * sinf(ch);
    float rz = dx * sinf(ch) + dz * cosf(ch);
    if (rz < 1) return -1;
    *ox = 200 + rx * 240 / rz + shake;
    *oy = 90 + (camy - y) * 240 / rz;
    return rz;
}

static void tri3(const float a[3], const float b[3], const float c[3], u32 col) {
    const float *v[3] = {a, b, c};
    Tri q = {.c = col};
    for (int i = 0; i < 3; i++) {
        float d = proj(v[i][0], v[i][1], v[i][2], &q.x[i], &q.y[i]);
        if (d < 0) return;
        q.d += d;
    }
    if (nt < 1600) tris[nt++] = q;
}

static void quad(const float a[3], const float b[3], const float c[3], const float d[3], u32 col) {
    tri3(a, b, c, col);
    tri3(a, c, d, col);
}

/* punto local del TIV -> mundo */
static void loc(float out[3], float x, float y, float z) {
    if (piv != 0) {
        float dz = z + 0.7f, nx = x * cosf(piv) + dz * sinf(piv);
        z = -0.7f - x * sinf(piv) + dz * cosf(piv); x = nx;
    }
    out[0] = bx + x * cosf(bh) + z * sinf(bh);
    out[1] = y;
    out[2] = bz - x * sinf(bh) + z * cosf(bh);
}

/* prisma: perfil lateral (z,y) estirado de x0 a x1 */
static void prism(int n, const float *z, const float *y, float x0, float x1, int g) {
    float a[3], b[3], c[3], d[3];
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n, s = g + (i % 3) * 14;
        loc(a, x0, y[i], z[i]); loc(b, x0, y[j], z[j]);
        loc(c, x1, y[j], z[j]); loc(d, x1, y[i], z[i]);
        quad(a, b, c, d, C2D_Color32(s, s, s + 8, 255));
    }
    for (int i = 1; i < n - 1; i++) {
        float side[2] = {x0, x1};
        for (int k = 0; k < 2; k++) {
            loc(a, side[k], y[0], z[0]); loc(b, side[k], y[i], z[i]);
            loc(c, side[k], y[i + 1], z[i + 1]);
            tri3(a, b, c, C2D_Color32(g - 15, g - 15, g - 7, 255));
        }
    }
}

static void box(float x0, float x1, float y0, float y1, float z0, float z1, int g) {
    float z[4] = {z0, z0, z1, z1}, y[4] = {y0, y1, y1, y0};
    prism(4, z, y, x0, x1, g);
}

static void drawTiv(void) {
    bx = px; bz = pz; bh = h;
    float z[6] = {-3, -3, -2, 0.8f, 3, 3}, y[6] = {0.7f, 1.4f, 2.6f, 2.6f, 1.3f, 0.5f};
    prism(6, z, y, -1.2f, 1.2f, 130);
    piv = tu;                                            /* torreta IMAX */
    box(-0.7f, 0.7f, 2.6f, 3.3f, -1.4f, 0, 75);
    if (door) {
        box(-0.5f, 0.5f, 3.6f, 3.7f, -0.1f, 0.4f, 55);   /* puerta abierta */
        box(-0.18f, 0.18f, 2.8f, 3.15f, 0, 0.35f, broken ? 200 : 20); /* camara */
    } else box(-0.5f, 0.5f, 2.75f, 3.25f, 0, 0.1f, 55);
    piv = 0;
    box(-0.08f, 0.08f, 2.6f, 4.3f, -2.1f, -1.95f, 40);   /* mastil */
    float wz[3] = {-2.3f, -1.1f, 2};
    for (int i = 0; i < 3; i++) {
        box(-1.5f, -1.2f, 0, 1, wz[i] - 0.5f, wz[i] + 0.5f, 30);
        box(1.2f, 1.5f, 0, 1, wz[i] - 0.5f, wz[i] + 0.5f, 30);
    }
    float low = anchored ? 0 : 0.45f;                    /* faldones */
    box(-1.6f, -1.52f, low, low + 0.7f, -0.4f, 2.8f, 175);
    box(1.52f, 1.6f, low, low + 0.7f, -0.4f, 2.8f, 175);
}

static void drawTornado(void) {
    float rx = cosf(h), rz = -sinf(h);
    for (int i = 0; i < 10; i++) {
        float y0 = i * 9, y1 = y0 + 9;
        float w0 = R * (0.25f + i * i * 0.012f), w1 = R * (0.25f + (i + 1) * (i + 1) * 0.012f);
        float o0 = sinf(t * 3 + i * 0.6f) * i, o1 = sinf(t * 3 + (i + 1) * 0.6f) * (i + 1);
        float a[3] = {tx + rx * (o0 - w0), y0, tz + rz * (o0 - w0)};
        float b[3] = {tx + rx * (o0 + w0), y0, tz + rz * (o0 + w0)};
        float c[3] = {tx + rx * (o1 + w1), y1, tz + rz * (o1 + w1)};
        float d[3] = {tx + rx * (o1 - w1), y1, tz + rz * (o1 - w1)};
        int g = 70 + (i % 2) * 18;
        quad(a, b, c, d, C2D_Color32(g, g, g, 225));
    }
    for (int i = 0; i < (ef == 3 ? 3 : ef == 4 ? 5 : 12); i++) { /* escombros */
        float an = t * 4 + i, rad = 10 + i % 7 * 4, y = i % 8 * 2;
        float a[3] = {tx + cosf(an) * rad, y, tz + sinf(an) * rad};
        float b[3] = {a[0] + 2, y + 0.6f, a[2]}, c[3] = {a[0], y + 2, a[2]};
        tri3(a, b, c, C2D_Color32(80, 55, 35, 255));
    }
}

/* torre Twistex: base piramidal, palo y veleta que gira */
static void drawProbe(float x, float z) {
    float top[3] = {x, 0.8f, z}, k = 0.6f;
    float b[4][3] = {{x-k,0,z-k},{x+k,0,z-k},{x+k,0,z+k},{x-k,0,z+k}};
    for (int i = 0; i < 4; i++)
        tri3(b[i], b[(i+1)%4], top, C2D_Color32(190 - i*25, 60, 40, 255));
    float p0[3] = {x-0.05f,0.8f,z}, p1[3] = {x+0.05f,0.8f,z}, p2[3] = {x+0.05f,2,z}, p3[3] = {x-0.05f,2,z};
    quad(p0, p1, p2, p3, C2D_Color32(40, 40, 40, 255));
    float a = t * 8, vx = cosf(a) * 0.5f, vz = sinf(a) * 0.5f;
    float v0[3] = {x-vx,2,z-vz}, v1[3] = {x+vx,2.1f,z+vz}, v2[3] = {x+vx,1.9f,z+vz};
    tri3(v0, v1, v2, C2D_Color32(240, 240, 240, 255));
}

static int near_(float x, float z) { return hypotf(x - cx, z - cz) < 160; }

static void drawMap(void) {
    static const float H[5][2] = {{25,60},{-30,130},{35,220},{-22,300},{40,380}};
    static const float V[4][2] = {{5,35},{-6,110},{6,200},{-5,330}};
    for (int i = 0; i < 5; i++) {                        /* casas */
        float x = H[i][0], z = H[i][1];
        if (hypotf(tx - x, tz - z) < R) down5[i] = 1;    /* destruida */
        if (!near_(x, z)) continue;
        bx = x; bz = z; bh = 0;
        box(-4, 4, 0, down5[i] ? 1 : 3.5f, -3, 3, 190);
        if (!down5[i]) {
            float rz[3] = {-3.5f, 0, 3.5f}, ry[3] = {3.5f, 6, 3.5f};
            prism(3, rz, ry, -4.3f, 4.3f, 90);
        }
    }
    for (int i = 0; i < 4; i++) {                        /* autos y camionetas */
        if (!near_(V[i][0], V[i][1])) continue;
        bx = V[i][0]; bz = V[i][1]; bh = i * 0.2f;
        box(-1, 1, 0.5f, 1.2f, -2.3f, 2.3f, i % 2 ? 210 : 100);
        if (i % 2) {                                     /* camioneta */
            box(-0.95f, 0.95f, 1.2f, 2.1f, 0, 1.3f, 70);
            box(-1, -0.85f, 1.2f, 1.6f, -2.3f, 0, 180);
            box(0.85f, 1, 1.2f, 1.6f, -2.3f, 0, 180);
        } else box(-0.9f, 0.9f, 1.2f, 1.9f, -1.3f, 0.8f, 60);
        for (int k = 0; k < 4; k++) {
            float wx = k % 2 ? 1 : -1.15f, wz = k < 2 ? 1.5f : -1.5f;
            box(wx, wx + 0.15f, 0, 0.8f, wz - 0.4f, wz + 0.4f, 25);
        }
    }
}

/* camino plano en tramos cortos (se dibuja antes que los objetos) */
static void road(float x0, float z0, float x1, float z1, u32 c) {
    float wx[4] = {x0, x1, x1, x0}, wz[4] = {z0, z0, z1, z1}, x[4], y[4];
    for (int i = 0; i < 4; i++)
        if (proj(wx[i], 0, wz[i], &x[i], &y[i]) < 0) return;
    C2D_DrawTriangle(x[0], y[0], c, x[1], y[1], c, x[2], y[2], c, 0);
    C2D_DrawTriangle(x[0], y[0], c, x[2], y[2], c, x[3], y[3], c, 0);
}

static void drawRoads(void) {
    for (int i = -12; i < 12; i++) {
        float z = (floorf(cz / 10) + i) * 10, x = (floorf(cx / 10) + i) * 10;
        road(-6, z, 6, z + 10, C2D_Color32(120, 85, 55, 255));       /* tierra */
        road(x, 165, x + 10, 175, C2D_Color32(75, 75, 80, 255));     /* calle */
        road(x, 265, x + 10, 273, C2D_Color32(120, 85, 55, 255));
    }
}

static int cmp(const void *a, const void *b) {
    float d = ((const Tri *)b)->d - ((const Tri *)a)->d;
    return (d > 0) - (d < 0);
}

int main(void) {
    gfxInitDefault();
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();
    consoleInit(GFX_BOTTOM, NULL);
    C3D_RenderTarget *top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    srand(osGetTime());
    reset();
    u64 last = osGetTime();

    while (aptMainLoop()) {
        hidScanInput();
        u32 down = hidKeysDown(), held = hidKeysHeld();
        circlePosition pad;
        hidCircleRead(&pad);
        u64 now = osGetTime();
        float dt = (now - last) / 1000.0f;
        if (dt > 0.1f) dt = 0.1f;
        last = now;
        if (down & KEY_START) break;
        if (down & KEY_SELECT) { reset(); consoleClear(); }

        float dist = hypotf(tx - px, tz - pz);
        float wind = dist > R ? vmax * R / dist : vmax * fmaxf(dist / R, 0.6f);

        if (state == 0) {
            t += dt;
            if (down & KEY_L) {
                if (!foot && speed < 5) {
                    foot = 1; view = 0; speed = 0; fh = h;
                    fx = px + cosf(h) * 3; fz = pz - sinf(h) * 3;
                } else if (foot && hypotf(fx - px, fz - pz) < 5) foot = 0;
            }
            if (foot) {
                if (abs(pad.dx) > 20) fh += pad.dx / 156.0f * 2.5f * dt;
                float v = abs(pad.dy) > 20 ? pad.dy / 156.0f * 7 : 0;
                fx += sinf(fh) * v * dt; fz += cosf(fh) * v * dt;
                speed = 0;
                if ((down & KEY_Y) && probes < 3) { sx[probes] = fx; sz[probes] = fz; probes++; }
            } else {
                if ((down & KEY_X) && speed < 5) { anchored = !anchored; spikes = 1; }
                if (!anchored) {
                    if (held & KEY_A) speed += 35 * dt;
                    else speed -= 12 * dt;
                    if (held & KEY_B) speed -= 70 * dt;
                    speed = fminf(fmaxf(speed, 0), 235);
                    if (abs(pad.dx) > 20) h += pad.dx / 156.0f * 1.5f * dt;
                } else speed = 0;
                if (held & KEY_DLEFT) tu -= 1.8f * dt;
                if (held & KEY_DRIGHT) tu += 1.8f * dt;
                if (down & KEY_DUP) door = 1;
                if ((down & KEY_DDOWN) && !broken) door = 0;
                if (down & KEY_Y) view = (view + 1) % 3;
                repair = (held & KEY_B) && broken && speed < 5 ? repair + dt : 0;
                if (repair > 3) { broken = 0; msg = "Camara reparada"; }
            }
            px += sinf(h) * speed * MPH * dt;
            pz += cosf(h) * speed * MPH * dt;

            /* escombros */
            spark -= dt;
            if (wind > 104 && (timer -= dt) < 0) {
                timer = 2 + rand() % 3;
                int e = rand() % 4;
                spark = 0.4f;
                msg = "Un escombro golpeo la cupula!";
                if (e == 1 && door) { broken = 1; msg = "Camara danada! Manten B"; }
                if (e == 2 && door) { door = 0; msg = "Puerta cerrada! Cruceta arriba"; }
                if (e == 3 && anchored && spikes) { spikes = 0; msg = "Se rompieron los spikes!"; }
            }
            if (anchored && !spikes && wind > 104) {
                px += (tx - px) / (dist + 1) * 1.5f * dt;
                pz += (tz - pz) / (dist + 1) * 1.5f * dt;
            }
            if (foot && wind > 104) state = 3;

            int stall = anchored && dist < R && inside < 120;
            if (dist < R) inside += dt;
            float vt = stall ? 0.3f : 35 * MPH;
            float want = atan2f(px - tx, pz - tz);
            if (inside < 120) th += sinf(want - th) * 0.15f * dt;
            tx += sinf(th) * vt * dt;
            tz += cosf(th) * vt * dt;

            px += sinf(h) * speed * MPH * dt;
            pz += cosf(h) * speed * MPH * dt;

            /* escombros */
            spark -= dt;
            if (wind > 104 && (timer -= dt) < 0) {
                timer = 2 + rand() % 3;
                int e = rand() % 4;
                spark = 0.4f;
                msg = "Un escombro golpeo la cupula!";
                if (e == 1 && door) { broken = 1; msg = "Camara danada! Manten B"; }
                if (e == 2 && door) { door = 0; msg = "Puerta cerrada! Cruceta arriba"; }
                if (e == 3 && anchored && spikes) { spikes = 0; msg = "Se rompieron los spikes!"; }
            }
            if (anchored && !spikes && wind > 104) {
                px += (tx - px) / (dist + 1) * 1.5f * dt;
                pz += (tz - pz) / (dist + 1) * 1.5f * dt;
            }
            if (foot && wind > 104) state = 3;

            float want = atan2f(px - tx, pz - tz);
            th += sinf(want - th) * 0.15f * dt;
            tx += sinf(th) * 35 * MPH * dt;
            tz += cosf(th) * 35 * MPH * dt;

            for (int i = 0; i < probes; i++)
                if (hypotf(tx - sx[i], tz - sz[i]) < R) hit[i] = 1;
            if ((held & KEY_R) && dist < R && !foot && door && !broken) rec += dt;
            if (!anchored && wind > vmax * 0.8f) state = 2;
            int ok = rec >= 5 && (hit[0] || hit[1] || hit[2]);
            if (state == 0 && ok && dist > R * 3) state = 1;
            if (state == 0 && t > 300) state = ok ? 1 : 4;
        }
        shake = (state == 0 && wind > 104) ? (rand() % 9 - 4) * (anchored ? 0.3f : 1.5f) : 0;

        if (view) {                 /* primera persona en la torreta */
            ch = h + (view == 2 ? tu : 0); camy = view == 2 ? 3.2f : 2.2f; cx = px; cz = pz;
        } else {
            ch = foot ? fh : h; camy = foot ? 3 : 5;
            float back = foot ? 6 : 12;
            cx = (foot ? fx : px) - sinf(ch) * back;
            cz = (foot ? fz : pz) - cosf(ch) * back;
        }
        nt = 0;
        if (state != 4 && t < 300) drawTornado();
        drawMap();
        if (!view) drawTiv();
        if (foot) {
            float a[3] = {fx-0.3f,0,fz}, b[3] = {fx+0.3f,0,fz}, c[3] = {fx,1.8f,fz};
            tri3(a, b, c, C2D_Color32(250, 210, 40, 255));
        }
        for (int i = 0; i < probes; i++) {
            drawProbe(sx[i], sz[i]);
        }
        qsort(tris, nt, sizeof(Tri), cmp);

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        C2D_TargetClear(top, C2D_Color32(110, 130, 160, 255));
        C2D_SceneBegin(top);
        C2D_DrawRectSolid(0, 90, 0, 400, 150, C2D_Color32(150, 125, 80, 255));
        for (int i = -5; i <= 5; i++)                    /* marcas del suelo */
            for (int j = -5; j <= 5; j++) {
                float ox, oy;
                if (proj((floorf(px / 15) + i) * 15, 0, (floorf(pz / 15) + j) * 15, &ox, &oy) > 0)
                    C2D_DrawRectSolid(ox, oy, 0, 3, 2, C2D_Color32(90, 70, 40, 255));
            }
        drawRoads();
        for (int i = 0; i < nt; i++) {
            Tri *q = &tris[i];
            C2D_DrawTriangle(q->x[0], q->y[0], q->c, q->x[1], q->y[1], q->c, q->x[2], q->y[2], q->c, 0);
        }
        if (dist < R)                                    /* dentro del tornado */
            C2D_DrawRectSolid(0, 0, 0, 400, 240, C2D_Color32(70, 65, 60, 110));
        u32 steel = C2D_Color32(45, 45, 52, 255);
        if (view == 2) {
            if (!door) C2D_DrawRectSolid(40, 30, 0, 320, 180, steel);
            else C2D_DrawRectSolid(185, 195, 0, 30, 30, broken ? C2D_Color32(200,40,40,255) : C2D_Color32(10,10,10,255));
            C2D_DrawRectSolid(0, 0, 0, 400, 30, steel);
            C2D_DrawRectSolid(0, 210, 0, 40, 30, steel);
            C2D_DrawRectSolid(0, 0, 0, 40, 210, steel);
            C2D_DrawRectSolid(360, 0, 0, 40, 240, steel);
        }
        if (view == 2) {             /* asiento de la torreta */
            u32 seat = C2D_Color32(120, 30, 30, 255);
            C2D_DrawRectSolid(60, 185, 0, 70, 55, seat);
            C2D_DrawRectSolid(55, 225, 0, 100, 15, seat);
        }
        if (view == 1) {             /* volante y tablero */
            u32 w = C2D_Color32(15, 15, 15, 255);
            C2D_DrawRectSolid(0, 0, 0, 400, 25, steel);
            C2D_DrawRectSolid(0, 0, 0, 20, 240, steel);
            C2D_DrawRectSolid(380, 0, 0, 20, 240, steel);
            C2D_DrawRectSolid(0, 185, 0, 400, 55, steel);
            float turn = abs(pad.dx) > 20 ? pad.dx / 156.0f : 0;
            for (int i = 0; i < 16; i++) {
                float a = i * 0.3927f, b = a + 0.3927f;
                C2D_DrawLine(120 + cosf(a) * 45, 205 + sinf(a) * 45, w,
                             120 + cosf(b) * 45, 205 + sinf(b) * 45, w, 7, 0);
            }
            for (int i = 0; i < 3; i++) {
                float a = turn + i * 1.5708f;
                C2D_DrawLine(120, 205, w, 120 + cosf(a) * 45, 205 + sinf(a) * 45, w, 6, 0);
            }
        }
        if (spark > 0) {             /* chispas */
            float ox = 200, oy = view == 2 ? 30 : 110;
            u32 y = C2D_Color32(255, 220, 60, 255);
            for (int i = 0; i < 12; i++)
                C2D_DrawLine(ox, oy, y, ox + rand() % 61 - 30, oy + rand() % 41 - 20, y, 2, 0);
        }
        C3D_FrameEnd(0);

        printf("\x1b[1;1HTORNADO INTERCEPT  -  EF%d\n\n", ef);
        const char *al = t < 10 ? "!! ALERTA DE TORNADO !!" : dist < 200 ? "!! TORNADO CERCA !!" : "";
        printf("%-38s\n", (int)(t * 3) % 2 ? al : "");
        float rel = atan2f(tx - px, tz - pz) - (foot ? fh : h);
        printf("Tornado: %-10s\n", cosf(rel) > 0.7f ? "ADELANTE" : cosf(rel) < -0.7f ? "ATRAS" :
               sinf(rel) > 0 ? "DERECHA" : "IZQUIERDA");
        printf("Dentro: %3.0f/120 s\n", inside);
        printf("Velocidad TIV: %3.0f mph   \n", speed);
        printf("Viento aqui:   %3.0f mph   \n", wind);
        printf("Distancia:     %4.0f m   \n", dist);
        printf("Anclado: %s\n", anchored ? "SI" : "NO");
        printf("Sondas: %d/3  Grabado: %.1f/5 s  \n\n", 3 - probes, rec);
        printf("%-38s\n", state == 1 ? "MISION CUMPLIDA!" : state == 2 ? "EL TIV VOLCO..." :
               wind > 104 && !anchored ? "PELIGRO! ANCLA YA (X)" : "");
        printf("%-38s\n", msg);
        printf("Puerta: %-7s Camara: %-7s\n", door ? "ABIERTA" : "CERRADA", broken ? "DANADA" : "OK");
        if (state == 3) printf("Te golpeo el tornado a pie!\n");
        if (state == 4) printf("El tornado se disipo. Intenta otra vez\n");
        printf("\nL salir/subir  Y sonda(a pie)/vista\nCruceta: girar y puerta\nA acelerar  B frenar  X anclar\nR grabar (dentro)\nSELECT reiniciar  START salir");
    }
    C2D_Fini();
    C3D_Fini();
    gfxExit();
    return 0;
}
