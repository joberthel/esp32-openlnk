<template>
  <nav aria-label="Breadcrumb">
    <ol class="flex flex-wrap items-center gap-1 font-mono text-sm">
      <li>
        <span
          v-if="segments.length === 0"
          aria-current="page"
          class="rounded px-1.5 py-0.5 font-semibold text-slate-100"
        >
          {{ rootLabel }}
        </span>
        <button
          v-else
          type="button"
          :aria-label="`Go to root ${rootLabel}`"
          class="rounded px-1.5 py-0.5 text-sky-400 transition hover:bg-slate-800 hover:underline"
          @click="$emit('navigate', '/')"
        >
          {{ rootLabel }}
        </button>
      </li>

      <template v-for="(seg, idx) in segments" :key="seg.path">
        <li aria-hidden="true" class="flex items-center text-slate-500">
          <ChevronRightIcon class="h-4 w-4" />
        </li>
        <li>
          <span
            v-if="idx === segments.length - 1"
            aria-current="page"
            class="rounded px-1.5 py-0.5 font-semibold text-slate-100"
          >
            {{ seg.name }}
          </span>
          <button
            v-else
            type="button"
            class="rounded px-1.5 py-0.5 text-sky-400 transition hover:bg-slate-800 hover:underline"
            @click="$emit('navigate', seg.path)"
          >
            {{ seg.name }}
          </button>
        </li>
      </template>
    </ol>
  </nav>
</template>

<script setup lang="ts">
import { computed } from 'vue';
import { ChevronRightIcon } from '@heroicons/vue/20/solid';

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
