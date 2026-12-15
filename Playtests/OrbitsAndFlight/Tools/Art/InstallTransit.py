"""Reimport rolling stock, station fittings and the service court."""
from pathlib import Path
import runpy
import unreal as u
tools=Path(__file__).resolve().parents[1]
rebuild=runpy.run_path(str(tools/'Art/ReimportGeometry.py'))['rebuild']
# The sprung carriage and pressure lines have their old mounting origins.
# Wheels now rotate in a separate guideway frame. Check both replacement
# bounds against the metric drawings, including the original end positions.
rebuild('FieldService','Transit',['MeridianExpress','ExpressCoachwork'],
        local_bounds={'MeridianExpress':[0.,0.,258.8,1050.,185.,207.8]})
rebuild('WorldKits','WorldKits',['ExpressUnderframe'],source_uvs=2,
        local_bounds={'ExpressUnderframe':[0.,11.45,182.4,724.3,166.55,148.6]})
rebuild('WorldKits','WorldKits',['ConcourseBay'],source_uvs=2)
rebuild('Architecture/RailGauge','Architecture/RailGauge',['CarriageOilGlass'])
rebuild('Architecture/ServiceCourt','Architecture/ServiceCourt',['WaitingShelter','CourierBarrow','BarrowWheel','ThreeLamps','ServiceCut'])
u.log('REFIT express saved')
