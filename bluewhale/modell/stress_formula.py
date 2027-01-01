"""Erzeugt resources/calib/stress_balance/stress_formula.stl: alles, was die Spannungsformel zum Abgleich braucht, in einem Druck.
Vorn die fuenf Spannungsstreifen mit Messkeil (stress_strips.py), dahinter die vier Bruchsaeulen (stress_test.py). Die
Saeulen stehen auf Sockeln: Ihre Kerben beginnen erst, wenn die Streifen fertig sind, sonst wuerde der Wechsel der
Duesentemperatur die Streifen stoeren."""
import sys, manifold3d as m, trimesh
import stress_strips as A, stress_test as B
SOCKEL = A.BEIN + A.DECK
g = m.Manifold.batch_boolean(A.teile() + [t.translate((0, A.N*A.PITCH, 0)) for t in B.teile(SOCKEL)], m.OpType.Add); k = g.to_mesh()
t = trimesh.Trimesh(k.vert_properties[:, :3], k.tri_verts); assert t.is_watertight and len(g.decompose()) == A.N + 2
t.export(sys.argv[1]); print(g.bounding_box(), round(g.volume()/1000*1.27, 1), 'g')
