<template>
  <span role="progressbar" :aria-valuenow="pct" aria-valuemin="0" aria-valuemax="100" :aria-label="label">
    <span aria-hidden="true" class="hl">{{ '█'.repeat(filled) }}{{ '░'.repeat(cells - filled) }}</span>
  </span>
</template>

<script setup lang="ts">
import { computed } from 'vue';

const props = withDefaults(
  defineProps<{
    pct: number;
    label: string;
    cells?: number;
  }>(),
  { cells: 20 },
);

const filled = computed(() => Math.max(0, Math.min(props.cells, Math.round((props.pct * props.cells) / 100))));
</script>
