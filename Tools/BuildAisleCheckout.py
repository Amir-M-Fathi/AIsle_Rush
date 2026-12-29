"""Run once in the Unreal Editor, outside PIE. Creates one new material; never overwrites an asset."""
import unreal as u

FOLDER = '/Game/MyStuff/FX/Checkout'
NAME = 'M_AR_Checkout'
PATH = FOLDER + '/' + NAME
LIB = u.MaterialEditingLibrary
ASSETS = u.EditorAssetLibrary
CODE = r"""
float2 p=(FloorUV-0.5)*3.6;
float x=p.x, y=p.y;
float r=length(p);
float aa=max(0.0005,0.6*fwidth(r));
float beat=0.5+0.5*sin(ClockSec*3.4);
float d=min(abs(r-.976)-.024,abs(r-.876)-.014);
float rings=1.-smoothstep(-aa,aa,d);
float halo=exp(-max(0.,d)*26.)*(.25+.08*beat);
float inside=1.-smoothstep(.97,1.,r);
float3 gold=float3(1.65,.85,.025);
float3 milk=float3(1.65,1.52,1.1);
float3 col=lerp(float3(1.,.51,.045),gold*(1.+beat*.18),rings);
float opacity=saturate(FillOpacity*inside+halo+rings);
// Rounded strokes for the basket, handle and wheels.
float cart=10.;
{
    float2 q=p-float2(-0.39,-0.385);
    float2 v=float2(0.11,0);
    cart=min(cart,length(q-v*saturate(dot(q,v)/dot(v,v)))-.033);
}
{
    float2 q=p-float2(-0.28,-0.385);
    float2 v=float2(0.097,0.479);
    cart=min(cart,length(q-v*saturate(dot(q,v)/dot(v,v)))-.033);
}
{
    float2 q=p-float2(-0.183,0.094);
    float2 v=float2(0.403,0);
    cart=min(cart,length(q-v*saturate(dot(q,v)/dot(v,v)))-.033);
}
{
    float2 q=p-float2(0.22,0.094);
    float2 v=float2(0.14,-0.354);
    cart=min(cart,length(q-v*saturate(dot(q,v)/dot(v,v)))-.033);
}
{
    float2 q=p-float2(0.36,-0.26);
    float2 v=float2(-0.61,0);
    cart=min(cart,length(q-v*saturate(dot(q,v)/dot(v,v)))-.033);
}

cart=min(cart,length(float2(abs(x-.015)-.177,y-.26))-.069);
float stroke=1.-smoothstep(-aa,aa,cart);
col=lerp(col,milk,stroke);
opacity=saturate(opacity+stroke+.12*exp(-32.*abs(cart)));
// Two rows of eleven squares, clipped inside the finish ring.
float strip=max(abs(x)-.605,abs(y-.713)-.11);
strip=max(strip,r-.948);
float flag=1.-smoothstep(-aa,aa,strip);
float pattern=sin((x+.605)*28.559933)*sin((y-.603)*28.559933);
float checkTone=smoothstep(-aa*15.,aa*15.,pattern);
col=lerp(col,lerp(float3(.036,.035,.041),milk,checkTone),flag);
opacity=lerp(opacity,1.,flag);
// Two chevrons, light travels from the aisle into the ring.
float cy=y-.39*abs(x);
float a1=max(abs(x)-.335,abs(cy-1.11)-.06);
float a2=max(abs(x)-.335,abs(cy-1.39)-.06);
float edge=min(a1,a2);
float arrows=1.-smoothstep(-aa,aa,edge);
float pulse=.5+.5*sin(ClockSec*5.+cy*6.);
float glow=.28*exp(-32.*max(edge,0.));
col=lerp(col,gold*(.84+.55*pulse),saturate(arrows+glow*4.));
opacity=saturate(opacity+arrows+glow);
return float4(col*Brightness*rcp(clamp(ViewExposure,.000001,10000.)),opacity);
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
    mat.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('two_sided',False)
    sources={'FloorUV':node(u.MaterialExpressionTextureCoordinate,-1180,-560),
             'ClockSec':node(u.MaterialExpressionTime,-1180,-400),
             'ViewExposure':node(u.MaterialExpressionEyeAdaptation,-1180,-245)}
    for index,(key,value) in enumerate([('Brightness',1.),('FillOpacity',.22)]):
        sources[key]=node(u.MaterialExpressionScalarParameter,-1180,-65+index*155,
                          parameter_name=u.Name(key),default_value=value)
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
    u.log('Checkout ready: '+PATH)

build()
