"""Run once in the Unreal Editor, outside PIE. Creates one new material; never overwrites an asset."""
import unreal as u

FOLDER = '/Game/MyStuff/FX/AisleBubble'
NAME = 'M_AR_Bubble_Cyan'
PATH = FOLDER + '/' + NAME
LIB = u.MaterialEditingLibrary
ASSETS = u.EditorAssetLibrary
CODE = r"""
float3 n = normalize(SurfaceDir);
float3 v = normalize(EyeDir);
float facing = saturate(dot(n,v));
float f = 1.0-facing;
float rim = pow(f, 2.45);
float edge = 1.0-smoothstep(0.10,0.30,facing);
float3 side = normalize(cross(v,float3(0.00007,0.0,1.0))+float3(0.00001,0,0));
float3 up = cross(side,v);
float2 plane = float2(dot(n,side),dot(n,up));
float arc = exp(-330.0*(facing-0.42)*(facing-0.42));
float glint = arc * pow(abs(dot(plane,float2(-0.74,0.673))),15.0)*3.3;
float2 uv = float2(atan2(n.y,n.x+0.000001)*5.092958,n.z*5.2);
uv.y += 0.045*sin(AgeSec*1.7);
float2 grid = float2(1.,1.7320508);
float2 a = (frac(uv/grid+0.5)-0.5)*grid;
float2 b = (frac(uv/grid)-0.5)*grid;
float2 cell = dot(a,a)<dot(b,b) ? a : b;
float2 id = uv-cell;
float2 p = abs(cell);
float h = max(p.x,dot(p,float2(.5,.8660254)));
float hash = frac(sin(dot(id,float2(41.47,87.13)))*1563.21);
float lines = smoothstep(.47,.497,h)*(1.-smoothstep(.72,.99,abs(n.z)));
float shimmer = pow(saturate(.5+.5*sin(AgeSec*2.7+hash*26.)),5.);
float hexes = lines*(.09+.75*shimmer)*smoothstep(.07,.58,f);
float spark = (1.-smoothstep(.025,.065,max(p.x,p.y)))*shimmer*step(.74,hash)*smoothstep(.12,.48,f);
float distanceFromHit = length(n-Contact.xyz);
float waveOffset = distanceFromHit-ImpactAge*4.4;
float wave = exp(-110.*waveOffset*waveOffset)*saturate(1.-ImpactAge/.49);
float flash = exp(-ImpactAge*13.);
float fracture = smoothstep(.001,.22,Dissolve);
float remain = 1.-smoothstep(hash*.74,hash*.74+.24,Dissolve);
float shine = glint + .85*edge + .52*hexes + 1.6*spark + wave + .35*flash + fracture*lines;
float3 rgb = float3(.002,.105,1.18) + float3(.0,.68,2.55)*rim + float3(.58,2.45,3.8)*shine;
float alpha = saturate(.072+.38*rim+.85*shine+.12*f);
// Normalize the emissive output independently in each split-screen view.
float compensation = rcp(clamp(ViewExposure,0.000001,10000.0));
return float4(rgb*Energy*compensation,alpha*remain*saturate(Energy*1.65));
"""

def build():
    if ASSETS.does_asset_exist(PATH):
        u.log_warning('Already exists, left unchanged: '+PATH)
        return
    if not ASSETS.does_directory_exist(FOLDER):
        ASSETS.make_directory(FOLDER)
    mat = u.AssetToolsHelpers.get_asset_tools().create_asset(NAME,FOLDER,u.Material,u.MaterialFactoryNew())
    if not mat:
        raise RuntimeError('Cannot create '+PATH)
    def node(cls,x,y,**props):
        obj=LIB.create_material_expression(mat,cls,x,y)
        for k,val in props.items():
            obj.set_editor_property(k,val)
        return obj
    def connect(a,b,pin=''):
        if not LIB.connect_material_expressions(a,'',b,pin):
            raise RuntimeError('Could not connect '+str(a)+' to '+str(b)+' '+pin)
    mat.set_editor_property('blend_mode',u.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('two_sided',False)
    sources={'SurfaceDir':node(u.MaterialExpressionPixelNormalWS,-1180,-560),
             'EyeDir':node(u.MaterialExpressionCameraVectorWS,-1180,-420)}
    for index,(key,value) in enumerate([('AgeSec',0.),('Energy',1.),('Dissolve',0.),('ImpactAge',2.)]):
        sources[key]=node(u.MaterialExpressionScalarParameter,-1180,-270+index*155,
                          parameter_name=u.Name(key),default_value=value)
    sources['Contact']=node(u.MaterialExpressionVectorParameter,-1180,380,
                            parameter_name=u.Name('Contact'),default_value=u.LinearColor(0,0,1,1))
    sources['ViewExposure']=node(u.MaterialExpressionEyeAdaptation,-1180,660)
    inputs=[]
    for key in sources:
        pin=u.CustomInput()
        pin.set_editor_property('input_name',u.Name(key))
        inputs.append(pin)
    shader=node(u.MaterialExpressionCustom,-710,-180,inputs=inputs,code=CODE,
                output_type=u.CustomMaterialOutputType.CMOT_FLOAT4)
    for k,obj in sources.items():
        connect(obj,shader,k)
    for is_rgb,prop in [(True,u.MaterialProperty.MP_EMISSIVE_COLOR),(False,u.MaterialProperty.MP_OPACITY)]:
        mask=node(u.MaterialExpressionComponentMask,-300,-160 if is_rgb else 100,
                  r=is_rgb,g=is_rgb,b=is_rgb,a=not is_rgb)
        connect(shader,mask)
        if not LIB.connect_material_property(mask,'',prop):
            raise RuntimeError('Material output connection failed: '+str(prop))
    LIB.recompile_material(mat)
    if not ASSETS.save_loaded_asset(mat,False):
        raise RuntimeError('Could not save '+PATH)
    u.log('AisleBubble ready: '+PATH)

build()
