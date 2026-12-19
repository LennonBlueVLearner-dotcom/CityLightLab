"""在 UE 5.6 项目中生成 CityLight V2、V3 对照材质、V4 积水材质和星川夜市发光材质。

启用 Python Editor Script Plugin 并重启编辑器，关闭生成材质的编辑窗口。
在「文件 → 执行 Python 脚本」中选择本文件。脚本从当前项目的 Plugins/CityLight
读取着色器，和脚本本身的位置无关。首次运行后等待着色器编译，查看输出日志。
已有的 V2、V3 材质保持原样。重跑只更新本脚本生成的 V4 和 V5 材质中的 Custom 代码。
手改或来源不明的同名资产会阻止写入。
"""

import hashlib
from pathlib import Path

import unreal as ue


MEL = ue.MaterialEditingLibrary
FOLDER = "/Game/CityLight"
TARGETS = (("M_CL2_1", 1), ("M_CL2_2", 2), ("M_CL2_4", 4), ("M_CL2_Glow", 0),
           ("M_CL3_1", 1), ("M_CL3_2", 2), ("M_CL3_4", 4), ("M_CL3_Glow", 0),
           ("M_CL4_1", 1), ("M_CL4_2", 2), ("M_CL4_4", 4), ("M_CL5_Glow", 0))


def version(name):
    return name.split("_")[1].removeprefix("CL")


def tags(name):
    suffix = "V" + version(name)
    return "CityLightCustomNode" + suffix, "CityLightSourceDigest" + suffix


def read_variants():
    plugins = ue.Paths.convert_relative_path_to_full(ue.Paths.project_plugins_dir())
    plugin = Path(plugins) / "CityLight"
    shared = plugin / "Source" / "CityLight" / "Public" / "CLShade.inl"
    if not shared.is_file():
        raise FileNotFoundError(f"[CityLight] 请检查项目插件目录，缺少 {shared}")
    functions = shared.read_text(encoding="utf-8-sig")
    if not functions.strip():
        raise ValueError(f"[CityLight] 着色器源文件为空 {shared}")
    bodies = {}
    for ver, shader in (("2", "CityLight.ush"), ("3", "CityLight3.ush"), ("4", "CityLight4.ush"), ("5", "CityLight5.ush")):
        path = plugin / "Shaders" / shader
        if not path.is_file():
            raise FileNotFoundError(f"[CityLight] 请检查项目插件目录，缺少 {path}")
        body = path.read_text(encoding="utf-8-sig")
        if "CL_SLOT_COUNT" not in body:
            raise ValueError(f"[CityLight] V{ver} 着色器缺少 CL_SLOT_COUNT")
        if ver != "2":
            if "CL_QUALITY" not in body:
                raise ValueError(f"[CityLight] V{ver} 着色器缺少 CL_QUALITY")
            body = body.replace("CL_QUALITY", "0")
        bodies[ver] = body
    prefix = "struct CLFunctions\n{\n" + functions + "\n};\nCLFunctions f;\n"
    variants = {}
    for name, slots in TARGETS:
        body = bodies[version(name)]
        variants[name] = prefix + body.replace("CL_SLOT_COUNT", str(slots))
    return variants


def connect(source, destination, pin=""):
    if not MEL.connect_material_expressions(source, "", destination, pin):
        raise RuntimeError(
            f"[CityLight] 无法连线 {source.get_name()} → {destination.get_name()} {pin}"
        )


def create_graph(material, code, texture):
    material.set_editor_property("material_domain", ue.MaterialDomain.MD_SURFACE)
    material.set_editor_property("blend_mode", ue.BlendMode.BLEND_OPAQUE)
    material.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("used_with_instanced_static_meshes", True)
    material.set_editor_property("float_precision_mode", ue.MaterialFloatPrecisionMode.MFPM_FULL)

    def node(cls, x, y, **properties):
        expression = MEL.create_material_expression(material, cls, x, y)
        if expression is None:
            raise RuntimeError(f"[CityLight] 无法创建 {cls.__name__}")
        for key, value in properties.items():
            expression.set_editor_property(key, value)
        return expression

    def rgb(name, default, x, y):
        parameter = node(ue.MaterialExpressionVectorParameter, x, y,
                         parameter_name=name, default_value=ue.LinearColor(*default, 1.0))
        mask = node(ue.MaterialExpressionComponentMask, x + 270, y,
                    r=True, g=True, b=True, a=False)
        connect(parameter, mask)
        return mask

    # Subtract the district origin in centimetres before converting to metres.
    # The default of a new World Position node is absolute world position.
    position = node(ue.MaterialExpressionWorldPosition, -1260, -620)
    origin = rgb("CLOrigin", (0.0, 0.0, 0.0), -1550, -470)
    local = node(ue.MaterialExpressionSubtract, -950, -530)
    connect(position, local, "A")
    connect(origin, local, "B")
    metres = node(ue.MaterialExpressionMultiply, -690, -490, const_b=0.01)
    connect(local, metres, "A")

    # Keep each interpolated component in 0..63. No large instance ID in a half varying.
    column = node(ue.MaterialExpressionPerInstanceCustomData, -1400, 140,
                  data_index=0, const_default_value=0.0)
    row = node(ue.MaterialExpressionPerInstanceCustomData, -1400, 285,
               data_index=1, const_default_value=0.0)
    address = node(ue.MaterialExpressionAppendVector, -1010, 190)
    connect(column, address, "A")
    connect(row, address, "B")
    interpolator = node(ue.MaterialExpressionVertexInterpolator, -720, 190)
    connect(address, interpolator)

    # The engine texture only supplies a valid Texture2D at material compile time.
    # The actor binds its own non-sRGB lookup texture and sampler at runtime.
    sampler = (ue.MaterialSamplerType.SAMPLERTYPE_COLOR if texture.get_editor_property("srgb")
               else ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    inputs = {
        "P": metres,
        "N": node(ue.MaterialExpressionPixelNormalWS, -700, -350),
        "Eye": node(ue.MaterialExpressionCameraVectorWS, -700, -230),
        "Table": node(ue.MaterialExpressionTextureObjectParameter, -780, -100,
                      parameter_name="CLTable", texture=texture, sampler_type=sampler),
        "Posters": node(ue.MaterialExpressionTextureObjectParameter, -780, 880,
                        parameter_name="CLAtlas", texture=texture, sampler_type=sampler),
        "Paving": node(ue.MaterialExpressionTextureObjectParameter, -780, 1050,
                       parameter_name="CLField", texture=texture, sampler_type=sampler),
        "Row": interpolator,
        "Climate": rgb("CLClimate", (0.0, 1.0, 1.0), -1010, 420),
        "Cam": rgb("CLCamera", (0.0, -0.4, 1.55), -1010, 675),
    }
    ver = version(material.get_name())
    if ver in ("3", "4"):
        inputs["Fine"] = node(ue.MaterialExpressionTextureObjectParameter, -780, 1220,
                              parameter_name="CLFine", texture=texture, sampler_type=sampler)
    if ver == "4":
        inputs["Water"] = node(ue.MaterialExpressionTextureObjectParameter, -780, 1390,
                               parameter_name="CLWater", texture=texture, sampler_type=sampler)
    pins = []
    for name in inputs:
        pin = ue.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    custom = node(ue.MaterialExpressionCustom, -360, -70,
                  description=material.get_name(), inputs=pins,
                  output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3, code=code)
    for name, source in inputs.items():
        connect(source, custom, name)
    if not MEL.connect_material_property(custom, "", ue.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError("[CityLight] 无法连接 Emissive Color")
    return custom


def digest(code):
    return hashlib.sha256(code.replace("\r\n", "\n").encode("utf-8")).hexdigest()


def existing_node(assets, material, path):
    # Store the subobject path instead of assuming an expression index or requiring
    # the material editor to be open. Never replace assets or reset expression graphs.
    if not isinstance(material, ue.Material) or material.get_path_name().split(".")[0] != path:
        raise RuntimeError(f"[CityLight] 路径已占用，保留原资产 {path}")
    node_tag, code_tag = tags(material.get_name())
    node_path = assets.get_metadata_tag(material, node_tag)
    if not node_path or not node_path.startswith(path + "."):
        raise RuntimeError(f"[CityLight] 同名材质缺少生成标记，保留原资产 {path}")
    custom = ue.find_object(None, node_path)
    if not isinstance(custom, ue.MaterialExpressionCustom):
        raise RuntimeError(f"[CityLight] 生成的 Custom 节点已被移除或重命名，保留 {path}")
    if digest(custom.get_editor_property("code")) != assets.get_metadata_tag(material, code_tag):
        raise RuntimeError(f"[CityLight] Custom 代码有手动修改，保留 {path}")
    return custom


def main():
    variants = read_variants()
    assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
    tools = ue.AssetToolsHelpers.get_asset_tools()
    texture = ue.load_asset("/Engine/EngineResources/DefaultTexture.DefaultTexture")
    if not isinstance(texture, ue.Texture2D):
        raise RuntimeError("[CityLight] 无法加载引擎默认 Texture2D")

    # Check all destinations before touching any asset.
    dirty = {pkg.get_name() for pkg in ue.EditorLoadingAndSavingUtils.get_dirty_content_packages()}
    existing = {}
    for name in variants:
        path = f"{FOLDER}/{name}"
        if path in dirty:
            raise RuntimeError(f"[CityLight] 请先处理未保存的修改 {path}")
        if assets.does_asset_exist(path):
            material = assets.load_asset(path)
            existing[name] = (material, existing_node(assets, material, path))

    for name, code in variants.items():
        if name in existing:
            material, custom = existing[name]
            if version(name) in ("2", "3"):
                ue.log(f"[CityLight] 保留已有对照材质 {name}")
                continue
            if digest(code) == digest(custom.get_editor_property("code")):
                ue.log(f"[CityLight] 已是最新版本 {name}")
                continue
            custom.set_editor_property("code", code)
        else:
            material = tools.create_asset(name, FOLDER, ue.Material, ue.MaterialFactoryNew())
            if material is None:
                raise RuntimeError(f"[CityLight] 创建材质失败 {FOLDER}/{name}")
            custom = create_graph(material, code, texture)
        MEL.recompile_material(material)
        node_tag, code_tag = tags(name)
        assets.set_metadata_tag(material, node_tag, custom.get_path_name())
        assets.set_metadata_tag(material, code_tag, digest(custom.get_editor_property("code")))
        if not assets.save_loaded_asset(material, False):
            raise RuntimeError(f"[CityLight] 保存失败 {material.get_path_name()}")
        ue.log(f"[CityLight] 已保存 {material.get_path_name()}")
    ue.log("[CityLight] 材质图已就绪。请等待着色器编译完成，并检查目标平台编译日志。")


if __name__ == "__main__":
    main()
