import sys,os,time
sys.path.insert(0,"/home/user/crazys-wm-grokmod/Docs&Tools/TownMap/blender")
name=sys.argv[1]; argv=sys.argv; sys.argv=["buildings.py"]
import buildings as B, lib, bpy
t=time.time()
B.BUILDINGS[name]()
# procedural colours do not export: a flat mean colour for each material
for m in bpy.data.materials:
    if not m.use_nodes: continue
    N=m.node_tree; b=next((n for n in N.nodes if n.type=='BSDF_PRINCIPLED'),None)
    if not b: continue
    i=b.inputs['Base Color']
    if i.is_linked:
        n=i.links[0].from_node; cols=[]
        seen=[n]
        while seen:
            n=seen.pop()
            if n.type=='VALTORGB': cols+=[list(e.color) for e in n.color_ramp.elements]
            for s in n.inputs:
                if s.type=='RGBA' and not s.is_linked and n.type in('TEX_BRICK','MIX','MIX_RGB'): cols.append(list(s.default_value))
                if s.is_linked: seen.append(s.links[0].from_node)
        for l in list(i.links): N.links.remove(l)
        if cols: i.default_value=[sum(c[k] for c in cols)/len(cols) for k in range(4)]
    for s in b.inputs:
        if s.name=='Normal':
            for l in list(s.links): N.links.remove(l)
bpy.ops.object.select_all(action='DESELECT')
ms=[o for o in bpy.data.objects if o.type=='MESH' and o.name in bpy.context.view_layer.objects]
for o in ms:
    if o.data.users>1: o.data=o.data.copy()
    o.select_set(True)
bpy.context.view_layer.objects.active=ms[0]
bpy.ops.object.convert(target='MESH')
bpy.ops.object.join()
for o in list(bpy.data.objects):
    if o.type!='MESH': bpy.data.objects.remove(o)
bpy.ops.export_scene.gltf(filepath=f"/home/user/g3d/{name}.glb",export_apply=True)
print(name,len(bpy.data.objects),round(time.time()-t,1),os.path.getsize(f"/home/user/g3d/{name}.glb")//1024,"KB")
