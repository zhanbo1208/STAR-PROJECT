"""Rebuild the placed Meridian Port in place, preserving its level identity and transform."""
import unreal as u

level=u.get_editor_subsystem(u.LevelEditorSubsystem)
assert level.load_level("/Game/Survey/SurveySystem")
actors=u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors()
port,=[actor for actor in actors if isinstance(actor,u.SurveyPort)]
port.modify()
port.build_districts()
counts={c.get_name():c.get_instance_count() for c in
        port.get_components_by_class(u.HierarchicalInstancedStaticMeshComponent)}
assert counts["JadePlatforms"]==counts["IrisPlatforms"]==6 and counts["BoardingSills"]==12,counts
assert counts["IrisExpressThroat"]==2 and counts["IrisDistrictThroats"]==10,counts
assert counts["GuideRails"]>0 and counts["BufferStops"]==12
assert counts["ObservationBays"]>counts["IrisPortalBays"]>0,counts
assert counts["CivicSeatBays"]>0 and counts["CivicCassettes"]>144,counts
assert counts["EstateRoad"]==5207 and counts["BlockDeck"]>0 and counts["CityPodium"]>0,counts
assert counts["LandingApron"]==12 and counts["MaintenanceHangar"]==6 and counts["TerminalHall"]==2,counts
exteriors=("CityPodium","BlockDeck","EstateRoad","MeridianConservatory","DistrictCollision",
           "MeridianGallery","MeridianRotunda","MeridianFinTower","LandingApron","MaintenanceHangar","TerminalHall")
for batch in port.get_components_by_class(u.HierarchicalInstancedStaticMeshComponent):
    if batch.get_name() in exteriors+("CivicSeatBays","CivicCassettes","CivicGalleryRibs"):
        assert batch.get_editor_property("static_mesh"),batch.get_name()
assert not any(counts.get(n,0) for n in ("JadePortalBays","RunningTunnelBays","JadeExpressThroat","JadeDistrictThroats")),counts
assert level.save_current_level()
print("TRANSIT_BAKED",port.get_actor_label(),counts)
assert level.load_level("/Engine/Maps/Entry")
assert level.load_level("/Game/Survey/SurveySystem")
port,=[actor for actor in u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors() if isinstance(actor,u.SurveyPort)]
restored={c.get_name():c.get_instance_count() for c in port.get_components_by_class(u.HierarchicalInstancedStaticMeshComponent)}
for name in exteriors+("CivicSeatBays","CivicCassettes","CivicGalleryRibs","CivicDeck","CivicPearl","ObservationBays","IrisPortalBays"):
    assert restored.get(name)==counts[name]>0,(name,counts[name],restored.get(name))
print("MERIDIAN_REFIT_RELOADED")
