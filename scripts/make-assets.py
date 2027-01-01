"""Run inside the CSS Unreal Editor (scripts/build.sh does): creates the key that leaves a hypertube.

An action, and a child of the game's player keys that maps it. Child contexts are switched on and off with their parent and
listed in the game's own key settings, which is what makes them rebindable. As in Hyperdepot.
"""
import unreal

tools = unreal.AssetToolsHelpers.get_asset_tools()


def table_text(key):
    """Translatable text from the string table Hypertweaks.cpp registers; a plain Python string would stay English."""
    text = unreal.TextLibrary.text_from_string_table("Hypertweaks", key)
    if not text.is_from_string_table() or "MISSING" in str(text):
        raise RuntimeError("No string table entry " + key)
    return text


def data_asset(name, cls):
    asset = tools.create_asset(name, "/Hypertweaks/Inputs", cls, None)
    if asset is None:
        raise RuntimeError("Could not create " + name)
    return asset


keys = data_asset("MC_Hypertweaks", unreal.FGChildInputMappingContext)
keys.set_editor_property("mDisplayName", table_text("KeyGroup"))
keys.set_editor_property("mParentContext", unreal.load_asset("/Game/FactoryGame/Inputs/Player/MC_PlayerActions"))
action = data_asset("IA_HypertweaksLeaveTube", unreal.InputAction)
settings = unreal.new_object(unreal.load_class(None, "/Script/EnhancedInput.PlayerMappableKeySettings"), outer=action)
settings.set_editor_property("Name", "Hypertweaks_LeaveTube")
settings.set_editor_property("DisplayName", table_text("KeyLeaveTube"))
action.set_editor_property("PlayerMappableKeySettings", settings)
key = unreal.Key()
key.import_text("K")
keys.map_key(action, key)
for asset in (action, keys):
    if not unreal.EditorAssetLibrary.save_loaded_asset(asset, False):
        raise RuntimeError("Could not save " + asset.get_name())
mapped = [str(m.get_editor_property("key").export_text()) for m in keys.get_editor_property("mappings")]
if not keys.get_editor_property("mParentContext") or mapped != ["K"]:
    raise RuntimeError("The key lost its parent or mapping: %s" % mapped)
unreal.log("Hypertweaks: key created")
