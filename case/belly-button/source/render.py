"""Pictures of the case, with Blender's Cycles. Run after belly.py: python render.py VIEW OUT.png   (pip install bpy)"""
import sys, os, math, bpy
from mathutils import Vector, Matrix
H = os.path.dirname(os.path.abspath(__file__)); view, out = sys.argv[1:3]; MD = H + '/../model/'
bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene
def mat(n, c, rough=.5, metal=0, img=None):
    m = bpy.data.materials.new(n); m.use_nodes = True; b = m.node_tree.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value = (*c, 1); b.inputs['Roughness'].default_value = rough; b.inputs['Metallic'].default_value = metal
    if img:
        t = m.node_tree.nodes.new('ShaderNodeTexImage'); t.image = bpy.data.images.load(img); L = m.node_tree.links
        L.new(t.outputs[0], b.inputs['Emission Color']); b.inputs['Emission Strength'].default_value = 1.0
    return m
O = mat('orange', (.86, .17, .025), .5); O2 = mat('lid', (.9, .25, .06), .5); dark = mat('dark', (.02, .02, .025), .3)
MATS = dict(front=O, back=O, wires=mat('wire', (.75, .72, .66)), **{'screen-glass': dark, 'screen-board': mat('blue', (.02, .06, .35), .4), 'screen-plugs': dark, 'screen-tips': mat('tin', (.7, .7, .7), .3, 1),
  'chip-board': mat('pcb', (.01, .012, .015), .35), 'chip-usb': mat('steel', (.75, .75, .77), .25, 1), 'chip-plugs': mat('plug', (.03, .03, .035), .5), 'chip-antenna': mat('ant', (.9, .02, .02), .4),
  'chip-boot': mat('sw', (.8, .8, .8), .4), 'chip-reset': mat('sw2', (.35, .35, .35), .4), 'chip-solder': mat('tin2', (.7, .7, .7), .3, 1)})
def load(n):
    bpy.ops.wm.stl_import(filepath=MD + n + '.stl'); o = bpy.context.object; o.data.materials.append(MATS[n])
    bpy.ops.object.shade_auto_smooth(angle=math.radians(28)); return o
def face():
    bpy.ops.mesh.primitive_circle_add(vertices=96, radius=16.2, fill_type='NGON'); o = bpy.context.object; me = o.data; uv = me.uv_layers.new()
    for l in me.loops: v = me.vertices[l.vertex_index].co; uv.data[l.index].uv = (.5 + v.x/32.4/1.0, .5 + v.y/32.4/1.0)
    o.data.materials.append(mat('face', (0, 0, 0), .3, img=H + '/../../../docs/images/screens/' + os.environ.get('FACE', 'idle.png')))
    o.matrix_world = Matrix.Translation((0, 1.57, 0)) @ Matrix.Rotation(math.radians(90), 4, 'X'); return o
SCREEN = ['screen-glass', 'screen-board', 'screen-plugs', 'screen-tips']; CHIP = ['chip-board', 'chip-usb', 'chip-plugs', 'chip-antenna', 'chip-boot', 'chip-reset', 'chip-solder']
lean = Matrix.Rotation(math.radians(-6), 4, 'X'); stand = -39.7*math.cos(math.radians(6)) - 0
def place(objs, M):
    bpy.context.view_layer.update()
    for o in objs: o.matrix_world = M @ o.matrix_world
def cam(pos, look, lens, floor=None, ortho=None):
    c = bpy.data.cameras.new('c'); o = bpy.data.objects.new('c', c); sc.collection.objects.link(o); o.location = pos
    o.rotation_euler = (Vector(look) - Vector(pos)).to_track_quat('-Z', 'Y').to_euler(); c.lens = lens; c.clip_end = 5000; sc.camera = o
    if floor is not None:
        bpy.ops.mesh.primitive_plane_add(size=6000, location=(0, 0, floor)); bpy.context.object.data.materials.append(mat('floor', (.8, .7, .58), .8))
def light(p, e, s, look=(0, 0, 0)):
    l = bpy.data.lights.new('l', 'AREA'); l.energy = e; l.size = s; o = bpy.data.objects.new('l', l); sc.collection.objects.link(o); o.location = p; o.rotation_euler = (Vector(look) - Vector(p)).to_track_quat('-Z', 'Y').to_euler()
size = (1200, 1000)
if view in ('front', 'back', 'side'):
    place([load(n) for n in ['front', 'back'] + SCREEN + CHIP] + [face()], lean)
    p = dict(front=(-95, -300, 70), back=(130, 300, 95), side=(-330, 14, 40))[view]; cam(p, (0, 12, -4), 105, stand)
    light((-200, -250 if view != 'back' else 250, 330), 1.7e6, 200); light((260, -120 if view != 'back' else 150, 160), 5e5, 220)
if view == 'below':
    place([load(n) for n in ['front', 'back'] + SCREEN + CHIP], Matrix()); cam((-40, -190, -290), (0, 12, -6), 105); light((-150, -200, -300), 2.4e6, 200); light((250, 100, -200), 6e5, 200)
if view == 'holes':                         # close, straight at his belly from below
    place([load(n) for n in ['front', 'back'] + SCREEN + CHIP], Matrix()); cam((-30, -110, -330), (0, 14, -28), 190); light((-150, -200, -300), 2.4e6, 200); light((250, 100, -200), 6e5, 200)
if view == 'open':                          # both halves lying as printed; chip and screen in place
    f = [load(n) for n in ['front', 'wires'] + SCREEN + CHIP]; place(f, Matrix.Translation((-44, 0, 0)) @ Matrix.Rotation(math.radians(90), 4, 'X'))
    place([load('back')], Matrix.Translation((44, 0, 34)) @ Matrix.Rotation(math.radians(-90), 4, 'X')); cam((-10, -265, 270), (0, -3, 8), 74, 0)
    light((-200, 150, 380), 1.7e6, 200); light((250, -200, 250), 5e5, 220); size = (1500, 950)
if view == 'parts':                         # exploded
    g = [(['front'], 0), (SCREEN, 34), (CHIP, 62), (['back'], 105)]
    for names, d in g:
        ob = [load(n) for n in names]; ob += [face()] if d == 0 and 0 else []
        for o, n in zip(ob, names):
            place([o], Matrix.Translation((0, d, 0)))
    cam((-330, 300, 170), (0, 56, -4), 68); light((-250, 350, 380), 3e6, 200); light((-300, -200, 200), 9e5, 220); size = (1500, 950)
w = bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True; w.node_tree.nodes['Background'].inputs[0].default_value = (1, .88, .72, 1); w.node_tree.nodes['Background'].inputs[1].default_value = .55
sc.render.engine = 'CYCLES'; sc.cycles.samples = int(os.environ.get('SPP', 40)); sc.cycles.use_denoising = True; sc.view_settings.view_transform = 'Standard'
k = float(os.environ.get('SCALE', 1)); sc.render.resolution_x, sc.render.resolution_y = int(size[0]*k), int(size[1]*k); sc.render.filepath = os.path.abspath(out); sc.render.image_settings.file_format = 'PNG'
bpy.ops.render.render(write_still=True)
