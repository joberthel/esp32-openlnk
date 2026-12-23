<template>
  <nav aria-label="Breadcrumb">
    <ol class="flex flex-wrap items-center">
      <li>
        <span v-if="segments.length === 0" aria-current="page" class="text-white">{{ rootLabel }}\</span>
        <button
          v-else
          type="button"
          :aria-label="`Go to root ${rootLabel}`"
          class="act px-0"
          @click="$emit('navigate', '/')"
        >
          {{ rootLabel }}\
        </button>
      </li>

      <li v-for="(seg, idx) in segments" :key="seg.path">
        <span v-if="idx === segments.length - 1" aria-current="page" class="text-white">{{ seg.name }}\</span>
        <button v-else type="button" class="act px-0" @click="$emit('navigate', seg.path)">{{ seg.name }}\</button>
      </li>
    </ol>
  </nav>
</template>

<script setup lang="ts">
import { computed } from 'vue';

const props = defineProps<{
  rootLabel: string;
  path: string;
}>();

defineEmits<{
  navigate: [path: string];
}>();

const segments = computed(() => {
  const parts = props.path.split('/').filter(Boolean);
  let acc = '';
  return parts.map((name) => {
    acc += '/' + name;
    return { name, path: acc };
  });
});
</script>
