<template>
  <SettingCard title="Overlap">
    <template #icon>
      <Icon icon="fa-solid fa-circle-half-stroke"></Icon>
    </template>

    <template #action>
      <ToggleSwitch
        :toggle="uiStore.ui.useOverlap"
        @toggle="uiStore.ui.useOverlap = !uiStore.ui.useOverlap"
      ></ToggleSwitch>
    </template>

    <template #content>
      <p class="txt-dark" style="">
        {{ $t('settings.overlap.dscr', { min: settingsStore.settings.minAngle, max: settingsStore.settings.maxAngle }) }}
      </p>
    </template>
  </SettingCard>
</template>

<script setup>
import SettingCard from '@/components/settings/SettingCard.vue';
import ToggleSwitch from '@/components/ToggleSwitch.vue';
import { useUIStore } from '@/stores/ui';
import { useSettingsStore } from '@/stores/settings';
const settingsStore = useSettingsStore();
const uiStore = useUIStore();
</script>
