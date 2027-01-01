"""Erzeugt resources/calib/stress_balance/stress_test.stl: vier gleiche Saeulen mit 4 Kerben im Abstand 12 mm.
Form nach der Bruchprobe vom 1.1.2027. Vier kurze statt zwei hoher Saeulen: gleich viele Bruchstellen, aber halb so hoch
und damit steifer beim Drucken; die vier Wiederholungen zeigen, wie stark die Messwerte streuen."""
import sys, numpy as np, manifold3d as m, trimesh
M, CS = m.Manifold, m.CrossSection
B, D, NB, ND, N, AB, K0, FUSS = 9, 6, 5, 3.5, 4, 12., 6., 1.6
def prisma(z):
    return [M.hull_points(np.array([(s*x/2, t*y/2, a) for s in (-1, 1) for t in (-1, 1)] + [(s*u/2, t*v/2, b) for s in (-1, 1) for t in (-1, 1)], float))
            for (a, x, y), (b, u, v) in zip(z, z[1:])]
def saeule(x, sockel=0.):
    """sockel: Hoehe eines Blocks unter der Saeule; die Kerben zaehlen ab dessen Oberkante"""
    k = [sockel + K0 + AB*i for i in range(N)]; hoch = sockel + (N + .5)*AB
    z = [(FUSS - .01, B + 4, D + 5), (sockel, B, D)] if sockel else [(FUSS - .01, B + 3, D + 3), (FUSS + 1.5, B, D)]
    for q in k: z += [(q - 2, B, D), (q - .4, NB, ND), (q + .4, NB, ND), (q + 2, B, D)]
    z += [(hoch, B, D)]
    s = M.batch_boolean(prisma(z), m.OpType.Add)
    for q in k:  # Nase: Druckpunkt 9 mm ueber der Kerbe, unten 45 Grad
        h = q + 9
        s += M.hull_points(np.array([(a, -D/2 + .1, c) for a in (-2, 2) for c in (h - 1.4, h + .9)] + [(a, -D/2 - 1.1, c) for a in (-2, 2) for c in (h - .2, h + .2)], float))
    return s.translate((x, 0, 0))
ORTE = (-33, -11, 11, 33)
def teile(sockel=0.):
    fuss = M.extrude(CS([[(-38, -11), (38, -11), (38, 11), (-38, 11)]]).offset(3, m.JoinType.Round, 2, 48), FUSS)
    return [fuss] + [saeule(x, sockel) for x in ORTE]
if __name__ == '__main__':
    g = M.batch_boolean(teile(), m.OpType.Add); k = g.to_mesh()
    t = trimesh.Trimesh(k.vert_properties[:, :3], k.tri_verts); assert t.is_watertight and len(g.decompose()) == 1
    t.export(sys.argv[1]); print(g.bounding_box(), round(g.volume()/1000*1.27, 1), 'g')
