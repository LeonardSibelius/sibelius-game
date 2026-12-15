"""Capture only the props named by the C++ suite, not entire marketplace packs."""
import re
from pathlib import Path
import unreal as u
pkg='/Game/SibeliusSuite'
lib=u.EditorAssetLibrary
name='PAL_SibeliusSuite'
path=pkg+'/'+name
src=(Path(__file__).resolve().parents[3]/'Source/SibeliusGame/HotelSuite.cpp').read_text()
paths=sorted(set(re.findall(r'Prop\(TEXT\("(/Game/[^"]+)"\)',src)))
assert len(paths)>10
assets=[u.load_asset(p) for p in paths]
assert all(assets),paths
if lib.does_asset_exist(path):
    label=u.load_asset(path)
else:
    factory=u.DataAssetFactory()
    factory.set_editor_property('data_asset_class',u.PrimaryAssetLabel)
    label=u.AssetToolsHelpers.get_asset_tools().create_asset(name,pkg,u.PrimaryAssetLabel,factory)
label.set_editor_property('explicit_assets',assets)
label.set_editor_property('label_assets_in_my_directory',True)
rules=label.get_editor_property('rules')
rules.set_editor_property('cook_rule',u.PrimaryAssetCookRule.ALWAYS_COOK)
label.set_editor_property('rules',rules)
assert lib.save_loaded_asset(label,False)
u.log('HOTEL cook label with %d props'%len(assets))

