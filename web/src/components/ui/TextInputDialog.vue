<template>
  <DialogShell :open="open" :title="title" :description="description" @cancel="$emit('cancel')">
    <div class="fld">
      <label :for="inputId">{{ label }}</label>
      <input
        :id="inputId"
        ref="inputEl"
        v-model="value"
        type="text"
        :maxlength="maxlength"
        :placeholder="placeholder"
        autocapitalize="characters"
        autocomplete="off"
        spellcheck="false"
        class="inp uppercase"
        @input="onInput"
        @keyup.enter="submit"
      />
    </div>
    <template #actions>
      <BaseButton @click="$emit('cancel')">Cancel</BaseButton>
      <BaseButton variant="primary" :disabled="!value.trim()" @click="submit">
        {{ confirmLabel }}
      </BaseButton>
    </template>
  </DialogShell>
</template>

<script setup lang="ts">
import { nextTick, ref, useId, watch } from 'vue';
import { normalizeDosInput } from '../../api';
import BaseButton from './BaseButton.vue';
import DialogShell from './DialogShell.vue';

const props = withDefaults(
  defineProps<{
    open: boolean;
    title: string;
    description?: string;
    label: string;
    placeholder?: string;
    initialValue?: string;
    maxlength?: number;
    confirmLabel?: string;
    dosMode?: 'none' | 'file' | 'folder';
  }>(),
  {
    initialValue: '',
    maxlength: 12,
    confirmLabel: 'Save',
    dosMode: 'none',
  },
);

const emit = defineEmits<{
  confirm: [value: string];
  cancel: [];
}>();

const inputId = useId();
const inputEl = ref<HTMLInputElement | null>(null);
const value = ref('');

watch(
  () => props.open,
  async (isOpen) => {
    if (isOpen) {
      value.value =
        props.dosMode === 'none'
          ? props.initialValue
          : normalizeDosInput(props.initialValue, props.dosMode === 'file');
      await nextTick();
      inputEl.value?.focus();
      inputEl.value?.select();
    }
  },
);

function onInput(event: Event) {
  if (props.dosMode === 'none') return;
  const target = event.target as HTMLInputElement;
  const normalized = normalizeDosInput(target.value, props.dosMode === 'file');
  value.value = normalized;
  if (target.value !== normalized) {
    target.value = normalized;
  }
}

function submit() {
  const trimmed = value.value.trim();
  const finalValue = props.dosMode === 'none' ? trimmed : trimmed.replace(/\.+$/, '');
  if (finalValue) {
    emit('confirm', finalValue);
  }
}
</script>
