import unreal as u,os
lib=u.EditorAssetLibrary
asset='/Game/Luna/LastTable'
if not lib.does_asset_exist(asset):
    task=u.AssetImportTask()
    for k,v in dict(automated=True,filename=os.path.join(os.path.dirname(__file__),'LastTable.wav'),destination_path='/Game/Luna',save=True,replace_existing=False).items():
        task.set_editor_property(k,v)
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
song=lib.load_asset(asset)
assert song
song.set_editor_property('looping', True)
lib.save_loaded_asset(song,False)
