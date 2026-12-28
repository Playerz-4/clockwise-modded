/* Keeps every pose inside its picture. Sitting, falling and dangling legs used to run off the bottom edge and come out
   sliced flat. The app stands each picture on its lowest drawn row, so moving a whole pose up or sideways is safe.
   Included by the tools/<name>_render.m files after render() and halo(). */
static void fit_move(Pose *p, double dx, double dy)
{
    double c = cos(p->rot), s = sin(p->rot), x = c * dx, y = -s * dx;       /* sideways, seen from inside the turned pose */
    p->hip.x += x; p->hip.y += y + dy; p->pivy += dy;
    for (int i = 0; i < 2; i++) { p->ank[i].x += x; p->ank[i].y += y + dy; }
}
static int fit_edge(const Pose *p, int side)                                /* outermost drawn pixel: 0 bottom, 1 left, 2 right, 3 top */
{
    static const double away[4][2] = { { 0, -70 }, { 24, 0 }, { -24, 0 }, { 0, 24 } };
    Pose q = *p; fit_move(&q, away[side][0], away[side][1]);
    uint32_t *im = render(&q, -1, 0); int best = side == 1 || side == 3 ? 9999 : -9999;
    for (int y = 0; y < PH_; y++) for (int x = 0; x < PW_; x++) if ((im[y * PW_ + x] >> 24) > 40) {
        int v = side == 0 || side == 3 ? y : x; if (side == 1 || side == 3 ? v < best : v > best) best = v;
    }
    free(im);
    return best - (int)(away[side][side == 1 || side == 2 ? 0 : 1] * SS);
}
static void fit_pose(int f, Pose *p)
{
    enum { ROOM = 4 };                                                      /* pixels left free for the soft light edge */
    static double up[FCOUNT], side[FCOUNT]; static int known;
    if (!known) {
        known = 1; double feet = 0;
        for (int i = 0; i < FCOUNT; i++) {
            Pose q; frame_pose(i, &q);
            int b = fit_edge(&q, 0) - (PH_ - 1 - ROOM), l = ROOM - fit_edge(&q, 1), r = fit_edge(&q, 2) - (PW_ - 1 - ROOM);
            if (b > 0) up[i] = b / (double)SS;
            side[i] = l > 0 && r > 0 ? (l - r) / 2.0 / SS : l > 0 ? l / (double)SS : r > 0 ? -r / (double)SS : 0;
            if ((i <= F_WALK5 || i >= F_WAVE0) && up[i] > feet) feet = up[i];
        }
        for (int i = 0; i < FCOUNT; i++) {
            if (i <= F_WALK5 || i >= F_WAVE0) up[i] = feet;                 /* on their feet: all alike, or they would bob */
            Pose q; frame_pose(i, &q); fit_move(&q, side[i], -up[i]);
            int t = fit_edge(&q, 3); if (t < 1) fprintf(stderr, "pose %d: head is %d px over the top\n", i, 1 - t);
            if (up[i] || side[i]) fprintf(stderr, "%d:%.1f,%.1f ", i, side[i], -up[i]);
        }
    }
    fit_move(p, side[f], -up[f]);
}
