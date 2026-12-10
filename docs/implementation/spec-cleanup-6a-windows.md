# Cleanup 6a window map

## Linked windows

Key each manifest binding by module, retail RVA and length. The size and offset columns refer to the linked object. All numbers in the table are hexadecimal.

| Module | RVA | Length | Linked owner (COFF) | Linked section | Object size | Slice offset |
|---|---:|---:|---|---|---:|---:|
| ANALYSIS | 0x3000 | 0x48 | `_analysis_rdata` | `.rdata` | 0x48 | 0 |
| REALITY | 0x3000 | 0x19c | `_reality_rdata` | `.rdata` | 0x1000 | 0 |
| MULTIP | 0xc000 | 0x1f0 | `_s_multip_rdata` | `.data` | 0x1f0 | 0 |
| MULTIP | 0x2cf4 | 0x2a | `_s_nametag` | `.rdata` | 0x2a | 0 |
| MULTIP switch | 0x3c90 | 0x40 | `_s_frame_actions` | `.rdata` | 0x40 | 0 |
| PANELS | 0xe000 | 0x1fb | `_panels_rdata` | `.rdata` | 0x1fb | 0 |
| CONTROLS | 0xd000 | 0x264 | `_controls_rdata` | `.data` | 0x2b8 | 0 |
| CONTROLS | 0xd268 | 0x50 | `_controls_rdata` | `.data` | 0x2b8 | 0x268 |
| HG2D | 0x61050 | 0x60 | `_device_guids` | `.rdata` | 0x60 | 0 |
| HOST | 0x16000 | 0x200 | Existing `WinMain` copy if anchorable | `.rdata` | 0x200 | 0 |
| SIM1 | 0x15000 | 0x759 | `_sim1_rdata` | `.rdata` | 0x759 | 0 |
| SOPWITHCAMEL_N | 0x1037 | 0xe | `_mdl_image` | `.data` | 0x7980 | 0x1037 |

The 95 remaining windows are the existing `rdata=` entries on `bin/gauges-all/Gauges/` rows in `tools/data_images.txt`. Each names its own linked `_gauge_rdata` in `.rdata`, with size equal to its manifest length and slice offset zero. Confirm the RVA and size against that gauge's `GAUGE_RDATA_RVA` and `GAUGE_RDATA_SIZE`.

Check the full REALITY slack `[0x19c, 0x1000)` and CONTROLS slot `[0x264, 0x268)` for zero bytes and no linked relocation overlap. CONTROLS fills the slot at runtime. The CD has a `HIGHLOW` relocation at RVA `0xd264`. Preserve MULTIP's jump-table relocation checks. For Sopwith, the relocation rule applies to the literal slice, since `mdl_image` also contains separately checked pointer fields.

## HG2D projective arrays

The owners are the named C arrays in `src/hg2d/hg2d_projective_tables.inc`, linked in `.rdata`. Pin the following ordered preferred-base CD VAs. Shapes are C dimensions and the innermost dimension is the row width in 32-bit words.

| Array | Shape | Row VAs in order |
|---|---|---|
| `projective_mip_fog_tails` | `[2][2][32]` | `0x2074435c 0x20745323 0x20748777 0x2074973e` |
| `projective_mip_tails` | `[2][2][32]` | `0x2074221e 0x20742d5f 0x2074663c 0x2074717c` |
| `projective_tails` | `[2][2][32]` | `0x2073460b 0x20734f16 0x20737f6b 0x20738875` |
| `projective_key_fog_tails` | `[2][2][32]` | `0x2073cefb 0x2073db57 0x20740268 0x20740ec4` |
| `projective_fog_tails` | `[2][2][32]` | `0x207361ed 0x20736f81 0x20739b4a 0x2073a8de` |
| `projective_key_tails` | `[2][2][32]` | `0x2073b69a 0x2073bf7c 0x2073ea09 0x2073f2eb` |
| `projective_mip_dither_fog_tails` | `[2][2][2][33]` | `0x2077600f 0x20774203 0x20778a75 0x20777539 0x20781972 0x2077fb66 0x207843d8 0x20782e9c` |
| `projective_mip_dither_tails` | `[2][2][2][33]` | `0x2077034d 0x2076ebba 0x207724c1 0x207713fe 0x2077bcb4 0x2077a522 0x2077de26 0x2077cd64` |
| `projective_dither_key_fog_tails` | `[2][2][2][33]` | `0x20763822 0x20762670 0x207656b5 0x207647f3 0x2076b237 0x2076a085 0x2076d0ca 0x2076c208` |
| `projective_dither_key_tails` | `[2][2][2][33]` | `0x2075fbf9 0x2075eee2 0x20761376 0x2076083f 0x20767610 0x207668f9 0x20768d8d 0x20768256` |
| `projective_dither_tails` | `[2][2][2][33]` | `0x2074c11e 0x2074ac87 0x2074de1a 0x2074cf93 0x20756573 0x207550dd 0x2075826d 0x207573e7` |
| `projective_dither_fog_tails` | `[2][2][2][33]` | `0x20751357 0x2074f844 0x2075394b 0x20752648 0x2075b7a8 0x20759c95 0x2075dd9c 0x2075ca99` |

## Strict identity comparator

Use the 4b gate's `pehash_norm.digest_strict` and `decode_symbols` for the PE inventory. If the external helper is unavailable, mirror those rules in a scratch comparator. The checkout's `tools/norm_pe.py` lacks this mode.

Require matching artifact paths across the complete `data-images` builds, including all 161 manifest images, both test gauges and every other PE produced by the target. For PEs, validate and omit only the COFF symbol and length-prefixed string tables, resolve long section names, and mask the COFF symbol pointer/count, PE and export timestamps, and checksum. Preserve headers, section bytes, exports and overlay bytes subject to those masks. Compare decoded symbols separately and allow only the exact per-artifact local end aliases enumerated from the new markers. Compare other compiled artifacts with 4b's resolved-relocation and local-alias rules where applicable.
