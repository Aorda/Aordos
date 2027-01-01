#!/bin/bash
# Writes the Roblox enums that the engine supports, with the names and numbers from Roblox's public documentation
# (https://github.com/Roblox/creator-docs, CC BY 4.0). Add a name to the list and run it again to support more.
set -e; cd "$(dirname "$0")/.."; W=$(mktemp -d); OUT=firmware/aordos/src/engine/objects/enums_data.h
LIST="CameraType EasingDirection EasingStyle HumanoidStateType KeyCode Material NormalId PartType PlaybackState RaycastFilterType RotationOrder SignalBehavior UserInputState UserInputType"
for e in $LIST; do echo $e; done | xargs -P8 -I{} curl -sf --max-time 30 -o "$W/{}.yaml" "https://raw.githubusercontent.com/Roblox/creator-docs/main/content/en-us/reference/engine/enums/{}.yaml"
{ echo "// Made by tools/make-enums.sh from Roblox's creator-docs (CC BY 4.0, (c) Roblox Corporation). Do not edit."
  for e in $LIST; do
    printf 'static const EnumItem ITEMS_%s[] = {' $e
    perl -ne 'if(/^  - name: (\S+)/){$n=$1} elsif(/^    value: (\d+)/){printf " { \"%s\", %d, &ENUMS[E_'$e'] },",$n,$1}' "$W/$e.yaml"; echo ' };'
  done
  echo "#include \"enums_more.h\""; echo "const EnumType ENUMS[] = {"; for e in $LIST; do echo "  { \"$e\", ITEMS_$e, sizeof ITEMS_$e / sizeof(EnumItem) },"; done; echo "#define MORE(e) { #e, ITEMS_##e, sizeof ITEMS_##e / sizeof(EnumItem) }"; echo "  MORE(SurfaceType), MORE(FormFactor), MORE(MeshType), MORE(ExplosionType)"; echo "#undef MORE"; echo "};"; } > "$OUT"
{ echo "// Made by tools/make-enums.sh"; printf 'enum EnumId { '; for e in $LIST; do printf 'E_%s, ' $e; done; echo "E_SurfaceType, E_FormFactor, E_MeshType, E_ExplosionType, E_COUNT };"; } > firmware/aordos/src/engine/objects/enum_ids.h
rm -rf "$W"; wc -c "$OUT"
