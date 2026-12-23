<template>
  <tr ref="rowEl" :class="{ 'row-drop': isDropTarget }">
    <td colspan="3" class="!border-l-0">
      <button
        type="button"
        :aria-label="`Go up to ${parentPath === '/' ? 'root' : parentPath}`"
        class="nm w-full bg-transparent text-white"
        @click="$emit('navigate', parentPath)"
      >
        <span>..</span>
        <span class="ml-4">►UP--DIR◄</span>
        <span v-if="isDropTarget" class="ml-4">Drop here to move to {{ parentPath }}</span>
      </button>
    </td>
  </tr>
</template>

<script setup lang="ts">
import { ref } from 'vue';
import { useDroppable } from '@dnd-kit/vue';

const props = defineProps<{
  parentPath: string;
}>();

defineEmits<{
  navigate: [path: string];
}>();

const rowEl = ref<HTMLElement | null>(null);

const { isDropTarget } = useDroppable({
  id: () => `drop:${props.parentPath}`,
  element: rowEl,
  data: () => ({ targetDir: props.parentPath }),
});
</script>
