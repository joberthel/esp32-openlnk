<template>
  <section class="rounded-xl border border-slate-800 bg-slate-900 p-4 sm:p-5">
    <div v-if="title || $slots.title || $slots.actions" class="mb-4 flex flex-wrap items-center justify-between gap-3">
      <div class="flex items-center gap-2">
        <slot name="title">
          <h2 class="text-base font-semibold text-slate-100">{{ title }}</h2>
        </slot>
      </div>
      <div v-if="$slots.actions" class="flex flex-wrap gap-2">
        <slot name="actions" />
      </div>
    </div>
    <slot />
  </section>
</template>

<script setup lang="ts">
defineProps<{
  title?: string;
}>();
</script>
