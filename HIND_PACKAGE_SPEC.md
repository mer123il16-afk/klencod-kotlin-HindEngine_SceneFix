# HIND Project Package v1 — give this file to any AI assistant
ZIP layout: `hind.json`, `scenes/*.hscene`, `assets/*`.
hind.json: {"format":1,"name":"My Game","startScene":"Main"}
Scene: UTF-8 text, fields separated by a real TAB (written below as |).

    HIND_SCENE|2
    CAM|35|25|12|0|0.5|0
    G|id|parentId(0=root)|active(1)|x,y,z|rotX,rotY,rotZ|sx,sy,sz|Name|Tag
    C|id|ComponentName|key=value|key=value

Components:
- MeshRenderer: mesh=0 cube,1 sphere,2 plane,3 cylinder,4 cone | color=r,g,b | metallic | roughness | castShadow
- ModelRenderer: asset=car.glb
- BoxCollider: enabled=1|autoFit=1|isTrigger=0
- Light: kind=2(sun) 0(point) 1(spot)|color|intensity|range
- PlayerController (tag Player): speed|jumpSpeed|gravity
- Rigidbody, AudioSource: clip=a.ogg, Script: file=a.lua, NpcAgent: speed|detectRange|damage
- Camera: enabled=1|offset=0,3,6|fov=60|target=ObjectName
Tag `Door` makes an automatic door.

Lua (file in assets/): Start(), Update(dt), FixedUpdate(dt), OnCollision(name).
API: getPosition([id]), setPosition(x,y,z[,id]), getRotation, setRotation, getVelocity, setVelocity,
getPlayer(), getInput() -> x,y,jump, find(name), spawn(id), destroy([id]), setActive(bool[,id]), log(text).
No other libraries than base, math, string, table. No UI, particles or terrain yet.
