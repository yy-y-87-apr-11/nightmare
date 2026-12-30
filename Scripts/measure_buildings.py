# Read-only measurement of WesterTown building blueprints: actor bounds,
# all components (incl. child actors), door/gate parts. Run via
# UnrealEditor-Cmd -run=pythonscript. Never saves anything.
import unreal

PATHS = [
    "/Game/WesterTown/Blueprints/Buildings/BP_B_Hotel",
    "/Game/WesterTown/Blueprints/Buildings/BP_B_GeneralStore",
    "/Game/WesterTown/Blueprints/Buildings/BP_B_CommonHouse1",
    "/Game/WesterTown/Blueprints/Buildings/BP_B_Storage",
]


def describe_actor(actor, label, depth=0):
    origin, extent = actor.get_actor_bounds(False)
    unreal.log("MEASURE %s boundsOrigin=(%.0f,%.0f,%.0f) extent=(%.0f,%.0f,%.0f) "
               "size=(%.0f,%.0f,%.0f) footprint=%.1fm2" % (
                   label, origin.x, origin.y, origin.z,
                   extent.x, extent.y, extent.z,
                   extent.x * 2, extent.y * 2, extent.z * 2,
                   extent.x * 2 * extent.y * 2 / 10000.0))
    comps = actor.get_components_by_class(unreal.ActorComponent)
    unreal.log("MEASURE %s components=%d" % (label, len(comps)))
    for comp in comps:
        name = comp.get_name()
        cls = comp.get_class().get_name()
        low = (name + " " + cls).lower()
        if isinstance(comp, unreal.ChildActorComponent):
            child = comp.get_editor_property("child_actor")
            child_cls = child.get_class().get_name() if child else "None"
            loc = comp.get_editor_property("relative_location")
            unreal.log("MEASURE %s CHILD %s class=%s childClass=%s loc=(%.0f,%.0f,%.0f)" % (
                label, name, cls, child_cls, loc.x, loc.y, loc.z))
            if child and depth < 2:
                describe_actor(child, label + "/" + name, depth + 1)
        elif isinstance(comp, unreal.PrimitiveComponent):
            try:
                b = comp.get_editor_property("bounds")
            except Exception:
                continue
            o, e = b.origin, b.box_extent
            if ("door" in low or "gate" in low or "entrance" in low
                    or (e.x > 225 and e.y > 225 and e.z > 80
                        and not isinstance(comp, unreal.StaticMeshComponent))):
                unreal.log("MEASURE %s PRIM %s class=%s centre=(%.0f,%.0f,%.0f) "
                           "size=(%.0f,%.0f,%.0f) collision=%s visible=%s" % (
                               label, name, cls, o.x, o.y, o.z,
                               e.x * 2, e.y * 2, e.z * 2,
                               comp.get_editor_property("collision_enabled"),
                               comp.get_editor_property("visible")))
    if depth == 0:
        # South-edge (facade) profile: prims whose centre is near min Y.
        prims = actor.get_components_by_class(unreal.PrimitiveComponent)
        south = []
        for prim in prims:
            try:
                b = prim.get_editor_property("bounds")
            except Exception:
                continue
            if b.origin.y - b.box_extent.y < origin.y - extent.y + 120 and b.box_extent.z > 60:
                south.append((prim.get_name(), b.origin, b.box_extent))
        unreal.log("MEASURE %s southEdgePrims=%d" % (label, len(south)))
        for name, o, e in south[:24]:
            unreal.log("MEASURE %s SOUTH %s centre=(%.0f,%.0f,%.0f) size=(%.0f,%.0f,%.0f)" % (
                label, name, o.x, o.y, o.z, e.x * 2, e.y * 2, e.z * 2))


subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
for path in PATHS:
    label = path.rsplit("/", 1)[-1]
    bp = unreal.load_asset(path)
    if not bp:
        unreal.log_warning("MEASURE %s MISSING %s" % (label, path))
        continue
    actor = subsystem.spawn_actor_from_class(
        bp.generated_class(), unreal.Vector(0.0, 0.0, 0.0), unreal.Rotator(0.0, 0.0, 0.0))
    if not actor:
        unreal.log_warning("MEASURE %s spawn failed" % label)
        continue
    describe_actor(actor, label)
    subsystem.destroy_actor(actor)

unreal.log("MEASURE done (no assets saved)")
