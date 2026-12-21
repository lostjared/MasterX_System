unit MutatrisAssets;

interface

const
  MutatrisEffectCount = 77;

function MutatrisEffectName(Index: integer): string;

implementation

function MutatrisEffectName(Index: integer): string;
begin
  result := 'background.frag.spv';
  case Index of
    -1: result := 'background.frag.spv';
    0: result := 'aurora_vortex.glsl.spv';
    1: result := 'chrome_spiderweb.glsl.spv';
    2: result := 'code-frac-aurora-vault.glsl.spv';
    3: result := 'code-frac-bass-singularity.glsl.spv';
    4: result := 'code-frac-chromatic-rift.glsl.spv';
    5: result := 'code-frac-cosmic-iris.glsl.spv';
    6: result := 'code-frac-crystal-tunnel.glsl.spv';
    7: result := 'code-frac-diamond-echo.glsl.spv';
    8: result := 'code-frac-electric-reef.glsl.spv';
    9: result := 'code-frac-fracture-garden.glsl.spv';
    10: result := 'code-frac-glitch-cathedral.glsl.spv';
    11: result := 'code-frac-infinite-stair.glsl.spv';
    12: result := 'code-frac-laser-orchid.glsl.spv';
    13: result := 'code-frac-liquid-mirror.glsl.spv';
    14: result := 'code-frac-mandala-pulse.glsl.spv';
    15: result := 'code-frac-neon-petals.glsl.spv';
    16: result := 'code-frac-ocean-kaleido.glsl.spv';
    17: result := 'code-frac-plasma-orbit.glsl.spv';
    18: result := 'code-frac-prism-wormhole.glsl.spv';
    19: result := 'code-frac-quartz-ripples.glsl.spv';
    20: result := 'code-frac-ruby-hyperspace.glsl.spv';
    21: result := 'code-frac-solar-lattice.glsl.spv';
    22: result := 'code-frac-spectral-hive.glsl.spv';
    23: result := 'code-frac-spiral-crown.glsl.spv';
    24: result := 'code-frac-velvet-recursion.glsl.spv';
    25: result := 'code-frac-vortex-bloom.glsl.spv';
    26: result := 'code-frac-zero-gravity-fold.glsl.spv';
    27: result := 'code-mirror-aurora-corridor.glsl.spv';
    28: result := 'code-mirror-bass-observatory.glsl.spv';
    29: result := 'code-mirror-celestial-palace.glsl.spv';
    30: result := 'code-mirror-chromatic-monolith.glsl.spv';
    31: result := 'code-mirror-crystal-ballroom.glsl.spv';
    32: result := 'code-mirror-diamond-horizon.glsl.spv';
    33: result := 'code-mirror-echo-temple.glsl.spv';
    34: result := 'code-mirror-electric-mandala.glsl.spv';
    35: result := 'code-mirror-fractured-opera.glsl.spv';
    36: result := 'code-mirror-glass-tesseract.glsl.spv';
    37: result := 'code-mirror-infinity-rose.glsl.spv';
    38: result := 'code-mirror-laser-pagoda.glsl.spv';
    39: result := 'code-mirror-liquid-chandelier.glsl.spv';
    40: result := 'code-mirror-nebula-lens.glsl.spv';
    41: result := 'code-mirror-neon-reliquary.glsl.spv';
    42: result := 'code-mirror-ocean-origami.glsl.spv';
    43: result := 'code-mirror-opal-wormhole.glsl.spv';
    44: result := 'code-mirror-plasma-catacombs.glsl.spv';
    45: result := 'code-mirror-prismatic-sanctum.glsl.spv';
    46: result := 'code-mirror-ripple-citadel.glsl.spv';
    47: result := 'code-mirror-solar-mosaic.glsl.spv';
    48: result := 'code-mirror-spectral-basilica.glsl.spv';
    49: result := 'code-mirror-velvet-kaleidoscope.glsl.spv';
    50: result := 'code-mirror-vortex-gallery.glsl.spv';
    51: result := 'code-mirror-zero-gravity-mirage.glsl.spv';
    52: result := 'complex_aura.glsl.spv';
    53: result := 'fractal_orchid.glsl.spv';
    54: result := 'glass_mosaic_flow.glsl.spv';
    55: result := 'glitch_bloom_wormhole.glsl.spv';
    56: result := 'glitch_folded_scanburn.glsl.spv';
    57: result := 'glitch_fractal_datamosh.glsl.spv';
    58: result := 'glitch_kaleido_tear.glsl.spv';
    59: result := 'glitch_logpolar_rift.glsl.spv';
    60: result := 'glitch_mandel_wound.glsl.spv';
    61: result := 'glitch_neon_escape.glsl.spv';
    62: result := 'glitch_psychic_tiles.glsl.spv';
    63: result := 'glitch_recursive_xor.glsl.spv';
    64: result := 'glitch_shard_stutter.glsl.spv';
    65: result := 'grad_fractal_aurora_mandala.glsl.spv';
    66: result := 'grad_fractal_crystal_bloom.glsl.spv';
    67: result := 'grad_fractal_electric_garden.glsl.spv';
    68: result := 'grad_fractal_hypernova_eye.glsl.spv';
    69: result := 'grad_fractal_inferno_lattice.glsl.spv';
    70: result := 'grad_fractal_nebula_gate.glsl.spv';
    71: result := 'grad_fractal_oceanic_void.glsl.spv';
    72: result := 'grad_fractal_prism_storm.glsl.spv';
    73: result := 'grad_fractal_solar_crown.glsl.spv';
    74: result := 'liquid_tessellation.glsl.spv';
    75: result := 'neon_topography.glsl.spv';
    76: result := 'polar_echo_lens.glsl.spv';
  end;
end;

end.
