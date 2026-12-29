"""Run outside PIE. Only updates slot 0 of SM_CheckoutSign. Save manually after preview."""
import unreal as u

def run():
    assets=u.EditorAssetLibrary
    lib=u.MaterialEditingLibrary
    root='/Game/MyStuff/assets/'
    mesh=assets.load_asset(root+'SM_CheckoutSign')
    tex=assets.load_asset(root+'T_CheckoutSign')
    if not isinstance(mesh,u.StaticMesh) or not isinstance(tex,u.Texture2D):
        raise RuntimeError('Expected SM_CheckoutSign and T_CheckoutSign under '+root)
    if len(mesh.get_editor_property('static_materials'))!=1:
        raise RuntimeError('Expected one material slot. Mesh unchanged.')
    name='M_AR_CheckoutSign_Readable'
    path=root+name
    if assets.does_asset_exist(path):
        u.log_warning('Already exists. To reuse, assign '+path+' to Element 0 manually.')
        return
    mat=u.AssetToolsHelpers.get_asset_tools().create_asset(name,root.rstrip('/'),u.Material,u.MaterialFactoryNew())
    if not mat:
        raise RuntimeError('Could not create material')
    mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
    def node(cls,x,y,**kwargs):
        n=lib.create_material_expression(mat,cls,x,y)
        for k,v in kwargs.items():
            n.set_editor_property(k,v)
        return n
    sample=node(u.MaterialExpressionTextureSample,-1100,-300,texture=tex)
    gain=node(u.MaterialExpressionScalarParameter,-1100,100,parameter_name=u.Name('Brightness'),default_value=1.0)
    exposure=node(u.MaterialExpressionEyeAdaptation,-1100,320)
    floor=node(u.MaterialExpressionMax,-810,320,const_b=0.00001)
    div=node(u.MaterialExpressionDivide,-560,90)
    mul=node(u.MaterialExpressionMultiply,-290,-130)
    for a,out,c,pin in [(exposure,'',floor,'A'),(gain,'',div,'A'),(floor,'',div,'B'),(sample,'RGB',mul,'A'),(div,'',mul,'B')]:
        if not lib.connect_material_expressions(a,out,c,pin):
            raise RuntimeError('Connection failed at '+str(c)+' '+pin)
    if not lib.connect_material_property(mul,'',u.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError('Emissive output failed')
    lib.recompile_material(mat)
    with u.ScopedEditorTransaction('Checkout sign material'):
        mesh.modify()
        mesh.set_material(0,mat)
    u.log('Checkout sign ready. Inspect the mesh and save M_AR_CheckoutSign_Readable, SM_CheckoutSign and T_CheckoutSign.')
run()
