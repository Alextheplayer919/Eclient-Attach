# Data provenance

- `bedrock_1.21.93_blocks.json`, `bedrock_1.21.93_items.json`
  - Source: https://github.com/PrismarineJS/minecraft-data
    (`data/bedrock/1.21.93/blocks.json`, `items.json`, MIT license).
  - Generated upstream from Mojang's `bedrock-samples` behavior pack plus
    community-maintained vanilla data.
  - Target client is 1.21.111; 1.21.93 is the closest published Bedrock data set.
    Block hardness and tool requirements are stable across these minor versions,
    but new blocks added after 1.21.93 will fall back to name inference.

Fields used from `blocks.json`: `name`, `hardness`, `material` (tool family),
`harvestTools` (minimum tool tier), `boundingBox` (collision), `diggable`.

Regenerate the C++ table with:

```
python3 tools/gen_block_table.py data/bedrock_1.21.93_blocks.json data/bedrock_1.21.93_items.json > src/generated_blocks.inc
```
