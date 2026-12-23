<template>
  <svg
    aria-hidden="true"
    :width="cols * 3"
    :height="rows.length * 3"
    :viewBox="`0 0 ${cols} ${rows.length}`"
    shape-rendering="crispEdges"
    class="block"
  >
    <path v-for="p in paths" :key="p.fill" :fill="p.fill" :d="p.d" />
  </svg>
</template>

<script setup lang="ts">
import { computed } from 'vue';

// One character per pixel, '.' is transparent. Colours are VGA palette entries.
const COLORS: Record<string, string> = {
  w: '#ffffff',
  g: '#aaaaaa',
  d: '#555555',
  G: '#55ff55',
  c: '#55ffff',
  y: '#ffff55',
  b: '#0000aa',
  k: '#000000',
};

const ICONS = {
  wifi: [
    '...w............w...',
    '...w............w...',
    '...g............g...',
    '...g...cccccc...g...',
    '...g..c......c..g...',
    '...g....cccc....g...',
    '...g...c....c...g...',
    '...g.....cc.....g...',
    '...g............g...',
    '...g............g...',
    '.wwwwwwwwwwwwwwwwww.',
    '.wggggggggggggggggd.',
    '.wgGGgGGgyygddddggd.',
    '.wggggggggggggggggd.',
    '.dddddddddddddddddd.',
    '...dd..........dd...',
  ],
  card: [
    '....wwwwwwwwwwwww...',
    '...wgggggggggggggd..',
    '..wggygygygygygygd..',
    '.wgggygygygygygygd..',
    '.wgggygygygygygygd..',
    '.wggggggggggggggggd.',
    '.wgbbbbbbbbbbbbbbgd.',
    '.wgbyyybbbbybbbbbgd.',
    '.wgbybbbybbbybbbbgd.',
    '.wgbybbbbbbbbybbbgd.',
    '.wgbybbbybbbbbybbgd.',
    '.wgbyyybbbbbbbbybgd.',
    '.wgbbbbbbbbbbbbbbgd.',
    '.wggggggggggggggggd.',
    '.wggggggggggggggggd.',
    '..ddddddddddddddddd.',
  ],
  pc: [
    '..wwwwwwwwwwwwwwwd..',
    '..wggggggggggggggd..',
    '..wgbbbbbbbbbbbbgd..',
    '..wgbwwbwbbbbbbbgd..',
    '..wgbbbbbbbbbbbbgd..',
    '..wgbyybyyybybbbgd..',
    '..wgbyyybybbbbbbgd..',
    '..wgbbbbbbbbbbbbgd..',
    '..wggggggggggggGgd..',
    '..dddddddddddddddd..',
    '.....gggggggggd.....',
    'wwwwwwwwwwwwwwwwwwwd',
    'wggggggggggggkkkkkgd',
    'wgGggggggggggggggggd',
    'dddddddddddddddddddd',
    '....................',
  ],
} as const;

const props = defineProps<{ name: keyof typeof ICONS }>();

const rows = computed<readonly string[]>(() => ICONS[props.name]);
const cols = computed(() => Math.max(...rows.value.map((r) => r.length)));

// Run-length encode each row into rectangles, grouped by colour.
const paths = computed(() => {
  const byColor: Record<string, string> = {};
  rows.value.forEach((row, y) => {
    let x = 0;
    while (x < row.length) {
      let n = 1;
      while (x + n < row.length && row[x + n] === row[x]) n++;
      if (row[x] !== '.') byColor[row[x]] = (byColor[row[x]] ?? '') + `M${x} ${y}h${n}v1h-${n}z`;
      x += n;
    }
  });
  return Object.entries(byColor).map(([k, d]) => ({ fill: COLORS[k], d }));
});
</script>
