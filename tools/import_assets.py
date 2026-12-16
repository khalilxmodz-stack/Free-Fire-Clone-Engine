#!/usr/bin/env python3
"""Import the provided game assets and convert its Bermuda glTF map to OBJ/MTL."""
from __future__ import annotations
import json, math, re, struct, sys, zipfile
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / "app" / "src" / "main" / "assets"
ARCHIVE = Path(sys.argv[1] if len(sys.argv) > 1 else ROOT / "FREEFIRECLONE.zip")
PREFIX = "FREEFIRECLONE/"
CHAR_OBJ = PREFIX + "white444_char/FREE FIRE NEW BUNNY BUNDLE 3D MODEL BY FFXAN.obj"
AK_OBJ = PREFIX + "free-fire-ak47/source/untitled.obj"
GLOO_OBJ = PREFIX + "gloowall/GLOO WALL.obj"
GLTF = PREFIX + "barmuda_map/scene.gltf"
COMPONENTS = {"SCALAR":1,"VEC2":2,"VEC3":3,"VEC4":4,"MAT2":4,"MAT3":9,"MAT4":16}
FORMATS = {5120:("b",1),5121:("B",1),5122:("h",2),5123:("H",2),5125:("I",4),5126:("f",4)}

def write_text(path: Path, content: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8", newline="\n")

def copy_member(zf: zipfile.ZipFile, member: str, destination: Path) -> None:
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_bytes(zf.read(member))

def decode_accessor(gltf, binary: bytes, index: int):
    accessor=gltf["accessors"][index]
    view=gltf["bufferViews"][accessor["bufferView"]]
    fmt,size=FORMATS[accessor["componentType"]]
    count=COMPONENTS[accessor["type"]]
    stride=view.get("byteStride",size*count)
    start=view.get("byteOffset",0)+accessor.get("byteOffset",0)
    unpacker="<"+fmt*count
    result=[]
    for i in range(accessor["count"]):
        values=struct.unpack_from(unpacker,binary,start+i*stride)
        if accessor.get("normalized",False) and accessor["componentType"]!=5126:
            maximum=float((1 << (size*8 - (1 if fmt in ("b","h") else 0)))-1)
            values=tuple(max(-1.0,v/maximum) if fmt in ("b","h") else v/maximum for v in values)
        result.append(values)
    return result

def identity():
    return [[1.,0.,0.,0.],[0.,1.,0.,0.],[0.,0.,1.,0.],[0.,0.,0.,1.]]

def matmul(a,b):
    return [[sum(a[r][k]*b[k][c] for k in range(4)) for c in range(4)] for r in range(4)]

def node_matrix(node):
    if "matrix" in node:
        flat=node["matrix"]
        return [[float(flat[c*4+r]) for c in range(4)] for r in range(4)]
    tx,ty,tz=node.get("translation",(0.,0.,0.))
    sx,sy,sz=node.get("scale",(1.,1.,1.))
    qx,qy,qz,qw=node.get("rotation",(0.,0.,0.,1.))
    r00=1-2*(qy*qy+qz*qz); r01=2*(qx*qy-qz*qw); r02=2*(qx*qz+qy*qw)
    r10=2*(qx*qy+qz*qw); r11=1-2*(qx*qx+qz*qz); r12=2*(qy*qz-qx*qw)
    r20=2*(qx*qz-qy*qw); r21=2*(qy*qz+qx*qw); r22=1-2*(qx*qx+qy*qy)
    return [[r00*sx,r01*sy,r02*sz,float(tx)],
            [r10*sx,r11*sy,r12*sz,float(ty)],
            [r20*sx,r21*sy,r22*sz,float(tz)],[0.,0.,0.,1.]]

def point_transform(m,p):
    x,y,z=map(float,p[:3])
    return (m[0][0]*x+m[0][1]*y+m[0][2]*z+m[0][3],
            m[1][0]*x+m[1][1]*y+m[1][2]*z+m[1][3],
            m[2][0]*x+m[2][1]*y+m[2][2]*z+m[2][3])

def normal_transform(m,n):
    x=m[0][0]*n[0]+m[0][1]*n[1]+m[0][2]*n[2]
    y=m[1][0]*n[0]+m[1][1]*n[1]+m[1][2]*n[2]
    z=m[2][0]*n[0]+m[2][1]*n[1]+m[2][2]*n[2]
    length=math.sqrt(x*x+y*y+z*z)
    return (x/length,y/length,z/length) if length>1e-9 else (0.,1.,0.)

def to_triangles(indices,mode):
    if mode==4:
        return [(indices[i],indices[i+1],indices[i+2]) for i in range(0,len(indices)-2,3)]
    if mode==5:
        return [(indices[i],indices[i+1],indices[i+2]) if i%2==0 else
                (indices[i+1],indices[i],indices[i+2]) for i in range(len(indices)-2)]
    if mode==6:
        return [(indices[0],indices[i],indices[i+1]) for i in range(1,len(indices)-1)]
    return []

def convert_map(zf):
    gltf=json.loads(zf.read(GLTF).decode("utf-8"))
    base=str(PurePosixPath(GLTF).parent)
    binary=zf.read(str(PurePosixPath(base)/gltf["buffers"][0]["uri"]))
    image_names=[]
    for image in gltf.get("images",[]):
        uri=image.get("uri")
        if uri:
            member=str(PurePosixPath(base)/uri)
            filename=Path(uri).name
            copy_member(zf,member,ASSETS/"models"/"textures"/filename)
            image_names.append(filename)
        else:
            image_names.append("")
    texture_image={}
    for index,texture in enumerate(gltf.get("textures",[])):
        source=texture.get("source")
        if source is not None and source<len(image_names):
            texture_image[index]=image_names[source]

    material_names=[]
    mtl_lines=["# Bermuda glTF materials converted for the native renderer."]
    for i,material in enumerate(gltf.get("materials",[])):
        raw=material.get("name") or f"material_{i}"
        name=f"gltf_{i}_"+re.sub(r"[^A-Za-z0-9_.-]+","_",raw).strip("_")
        material_names.append(name)
        pbr=material.get("pbrMetallicRoughness",{})
        tex=pbr.get("baseColorTexture",{})
        image=texture_image.get(tex.get("index"),"")
        mtl_lines.extend([f"newmtl {name}","Kd 1 1 1"])
        if image:
            mtl_lines.append(f"map_Kd textures/{image}")
        mtl_lines.append("")

    obj_lines=["# Converted from supplied Bermuda glTF; original ZIP retained at repository root.",
               "mtllib map.mtl"]
    vertex_offset=texcoord_offset=normal_offset=mesh_count=triangle_count=0
    nodes=gltf.get("nodes",[])
    scenes=gltf.get("scenes",[])
    scene_index=gltf.get("scene",0)
    roots=scenes[scene_index].get("nodes",[]) if scenes else list(range(len(nodes)))

    def emit_mesh(mesh_index,world,object_name):
        nonlocal vertex_offset,texcoord_offset,normal_offset,mesh_count,triangle_count
        mesh=gltf["meshes"][mesh_index]
        for primitive in mesh.get("primitives",[]):
            attr=primitive.get("attributes",{})
            if "POSITION" not in attr:
                continue
            positions=decode_accessor(gltf,binary,attr["POSITION"])
            normals=decode_accessor(gltf,binary,attr["NORMAL"]) if "NORMAL" in attr else []
            uvs=decode_accessor(gltf,binary,attr["TEXCOORD_0"]) if "TEXCOORD_0" in attr else []
            if primitive.get("indices") is not None:
                indices=[int(v[0]) for v in decode_accessor(gltf,binary,primitive["indices"])]
            else:
                indices=list(range(len(positions)))
            triangles=to_triangles(indices,primitive.get("mode",4))
            if not triangles:
                continue
            mesh_count+=1
            safe_name=re.sub(r"[^A-Za-z0-9_.-]+","_",object_name or mesh.get("name","map_part"))
            obj_lines.append(f"o {safe_name}_{mesh_count}")
            material=primitive.get("material")
            if material is not None and material<len(material_names):
                obj_lines.append(f"usemtl {material_names[material]}")
            for p in positions:
                x,y,z=point_transform(world,p)
                obj_lines.append(f"v {x:.8g} {y:.8g} {z:.8g}")
            for uv in (uvs if uvs else [(0.,0.) for _ in positions]):
                obj_lines.append(f"vt {float(uv[0]):.8g} {float(uv[1]):.8g}")
            for normal in (normals if normals else [(0.,1.,0.) for _ in positions]):
                x,y,z=normal_transform(world,normal)
                obj_lines.append(f"vn {x:.8g} {y:.8g} {z:.8g}")
            for tri in triangles:
                obj_lines.append("f "+" ".join(
                    f"{vertex_offset+v+1}/{texcoord_offset+v+1}/{normal_offset+v+1}" for v in tri))
                triangle_count+=1
            vertex_offset+=len(positions)
            texcoord_offset+=len(positions)
            normal_offset+=len(positions)

    def walk(index,parent_matrix,parent_name=""):
        node=nodes[index]
        world=matmul(parent_matrix,node_matrix(node))
        raw_name=node.get("name") or ""
        # Keep semantic parent names (Terrain, Building, Water, RockWall)
        # when the glTF exporter inserts intermediate material/object nodes.
        if raw_name and not raw_name.startswith(
                ("Object_","Collada ","Sketchfab_","GLTF_","Material_")):
            own_name=raw_name
        else:
            own_name=parent_name
        if node.get("mesh") is not None:
            emit_mesh(node["mesh"],world,own_name)
        for child in node.get("children",[]):
            walk(child,world,own_name)

    for root in roots:
        walk(root,identity())
    if mesh_count==0:
        for index in range(len(gltf.get("meshes",[]))):
            emit_mesh(index,identity(),f"mesh_{index}")
    write_text(ASSETS/"models"/"map.obj","\n".join(obj_lines)+"\n")
    write_text(ASSETS/"models"/"map.mtl","\n".join(mtl_lines)+"\n")
    return mesh_count,triangle_count

def obj_materials(zf,member):
    raw=zf.read(member).decode("utf-8",errors="replace")
    names=[]
    for line in raw.splitlines():
        if line.strip().startswith("usemtl "):
            name=line.strip()[7:].strip()
            if name and name not in names:
                names.append(name)
    return raw,names

def prepare_obj(zf,source,output,mtl_name,textures):
    raw,materials=obj_materials(zf,source)
    if not materials:
        materials=[Path(output).stem.replace("-","_").replace(" ","_")]
    output_lines=[]
    mtllib_done=False
    first_material_done=False
    for line in raw.splitlines():
        stripped=line.strip()
        if stripped.startswith("mtllib "):
            if not mtllib_done:
                output_lines.append(f"mtllib {mtl_name}")
                mtllib_done=True
            continue
        if not mtllib_done and stripped.startswith(("o ","g ","v ")):
            output_lines.append(f"mtllib {mtl_name}")
            mtllib_done=True
        output_lines.append(line)
        if not first_material_done and stripped.startswith(("o ","g ")):
            if not any(x.strip().startswith("usemtl ") for x in output_lines):
                output_lines.append(f"usemtl {materials[0]}")
                first_material_done=True
    if not mtllib_done:
        output_lines.insert(0,f"mtllib {mtl_name}")
    if not any(x.strip().startswith("usemtl ") for x in output_lines):
        first_vertex=next((i for i,x in enumerate(output_lines) if x.lstrip().startswith("v ")),len(output_lines))
        output_lines.insert(first_vertex,f"usemtl {materials[0]}")
    write_text(ASSETS/output,"\n".join(output_lines)+"\n")
    mtl=["# Generated because the source archive did not include its referenced MTL file."]
    for index,material in enumerate(materials):
        mtl.extend([f"newmtl {material}","Kd 1 1 1"])
        if textures:
            mtl.append(f"map_Kd {textures[min(index,len(textures)-1)][1]}")
        mtl.append("")
    write_text((ASSETS/output).parent/mtl_name,"\n".join(mtl)+"\n")
    return materials

def safe_copy(zf,member,target):
    rel=PurePosixPath(member.replace("\\","/"))
    if rel.is_absolute() or any(p in ("",".","..") for p in rel.parts):
        raise ValueError(f"Unsafe ZIP path: {member}")
    copy_member(zf,member,target)

def run():
    if not ARCHIVE.is_file() or not zipfile.is_zipfile(ARCHIVE):
        raise SystemExit(f"Missing or invalid asset archive: {ARCHIVE}")
    names=set()
    ASSETS.mkdir(parents=True,exist_ok=True)
    catalog={"source_archive":ARCHIVE.name,"assets":{}}
    with zipfile.ZipFile(ARCHIVE) as zf:
        names={i.filename for i in zf.infolist() if not i.is_dir()}
        for member in (CHAR_OBJ,AK_OBJ,GLOO_OBJ,GLTF):
            if member not in names:
                raise SystemExit(f"Required asset is missing from ZIP: {member}")

        character_images=sorted(n for n in names
            if n.startswith(PREFIX+"white444_char/textures/") and Path(n).suffix.lower() in (".png",".jpg",".jpeg"))
        char_textures=[]
        for member in character_images:
            filename=Path(member).name
            safe_copy(zf,member,ASSETS/"models"/"player_textures"/filename)
            char_textures.append((member,"player_textures/"+filename))
        player_materials=prepare_obj(zf,CHAR_OBJ,"models/player.obj","player.mtl",char_textures)

        ak_source=PREFIX+"free-fire-ak47/textures/AK47.png"
        ak_textures=[]
        if ak_source in names:
            safe_copy(zf,ak_source,ASSETS/"models"/"textures"/"AK47.png")
            ak_textures=[(ak_source,"textures/AK47.png")]
        ak_materials=prepare_obj(zf,AK_OBJ,"models/ak47.obj","ak47.mtl",ak_textures)

        gloo_source=PREFIX+"gloowall/glowaal_texture_skin.png"
        gloo_textures=[]
        if gloo_source in names:
            safe_copy(zf,gloo_source,ASSETS/"models"/"textures"/"gloowall_texture_skin.png")
            gloo_textures=[(gloo_source,"textures/gloowall_texture_skin.png")]
        gloo_materials=prepare_obj(zf,GLOO_OBJ,"models/gloo_wall.obj","gloo_wall.mtl",gloo_textures)

        parts,triangles=convert_map(zf)
        ui_sources={
            PREFIX+"loading_background.jpeg":"ui/loading_background.jpeg",
            PREFIX+"lobby_background.png":"ui/lobby_background.png",
            PREFIX+"logo_kixStudio_whenstartgame.png":"ui/logo_kixStudio_whenstartgame.png",
        }
        for source,target in ui_sources.items():
            if source in names:
                safe_copy(zf,source,ASSETS/target)
                catalog["assets"][target]={"source":source,"role":"UI artwork"}

        catalog["assets"].update({
            "models/player.obj":{"source":CHAR_OBJ,"role":"player character","materials":player_materials},
            "models/ak47.obj":{"source":AK_OBJ,"role":"AK47 weapon","materials":ak_materials},
            "models/gloo_wall.obj":{"source":GLOO_OBJ,"role":"Gloo Wall deployable","materials":gloo_materials},
            "models/map.obj":{"source":GLTF,"role":"Bermuda map converted from glTF","parts":parts,"triangles":triangles},
            "models/player_textures":{"source":character_images,"role":"character material textures, ordered by OBJ material slots"},
            "models/textures":{"source":[ak_source,gloo_source,
                PREFIX+"barmuda_map/textures/material_0_baseColor.png",
                PREFIX+"barmuda_map/textures/Material_001_baseColor.png"],"role":"AK47, Gloo Wall and Bermuda textures"}
        })
    write_text(ASSETS/"asset_catalog.json",json.dumps(catalog,indent=2,ensure_ascii=False)+"\n")
    credits="""# Asset credits and provenance

## Bermuda Remastered map
- Title: Bermuda Remastered | FREE FIRE
- Author: 3D KING FF
- Source: https://sketchfab.com/3d-models/bermuda-remastered-free-fire-8aa9f5f66fad44188369a12dbc6419c7
- License declared in the supplied glTF: CC BY 4.0
- The glTF node transforms, UVs, normals and material texture references are preserved in the generated OBJ/MTL. The original archive remains in the repository root.

## Other supplied assets
The Bunny character, AK47, Gloo Wall and UI images were supplied in FREEFIRECLONE.zip. The ZIP did not include the MTL files referenced by the character and AK47 OBJ, so the importer creates material libraries and attaches the supplied images by material order. Confirm redistribution rights for those assets before public distribution.

## Generated files
app/src/main/assets/asset_catalog.json records each runtime asset and its source path.
"""
    write_text(ROOT/"docs"/"ASSET_CREDITS.md",credits)
    print("=== ASSET IMPORT COMPLETE ===")
    print(f"player character: {len(player_materials)} materials, {len(char_textures)} supplied images")
    print("AK47 and Gloo Wall models/materials imported")
    print(f"Bermuda map: {parts} mesh parts, {triangles} triangles")
    print("Lobby, loading and start-logo artwork imported")
    print("asset_catalog.json and ASSET_CREDITS.md generated")

if __name__=="__main__":
    run()
