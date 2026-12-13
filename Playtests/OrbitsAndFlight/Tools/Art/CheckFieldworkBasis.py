"""Read back packed vertex frames and four-way pressure-wing codes in the current editor."""
import os
import unreal as u

defaults='CrewCabin/CrewFuselage,CrewCabin/CrewHatch,Fieldwork/FuselageOccluder'
targets=os.environ.get('FIELDWORK_CHECK_MESHES',defaults).split(',')
for k in targets:
    name='/Game/Survey/'+k
    mesh=u.load_asset(name)
    if not mesh:raise FileNotFoundError(name)
    u.SystemLibrary.execute_console_command(None,'survey.FieldworkBasis '+name)
    u.log(f'Fieldwork measured {name} at {mesh.get_num_lods()} levels')
