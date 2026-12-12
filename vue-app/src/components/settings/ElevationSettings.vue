<template>
  <SettingCard :title="$t('settings.elevation.title')">
    <template #icon>
      <Icon icon="fa-solid fa-arrows-up-down"></Icon>
    </template>

    <template #action>
      <ToggleSwitch
        :toggle="settingsStore.settings.elEnabled"
        :disabled="settingsStore.isLockedByElse"
        @toggle="toggle()"
      ></ToggleSwitch>
    </template>

    <template #content>
      <p class="txt-dark">{{ $t('settings.elevation.dscr') }}</p>

      <div v-if="settingsStore.hasElevation" class="flex-vst gap-half border-box">
        <div class="el-row">
          <label for="el-adc-channel">{{ $t('settings.elevation.adcChannel') }}</label>
          <select
            id="el-adc-channel"
            :value="settingsStore.settings.elAdcChannel"
            :disabled="settingsStore.isLockedByElse"
            @change="settingsStore.setElAdcChannel(Number($event.target.value))"
          >
            <option v-for="ch in settingsStore.elAdcChannels" :key="ch" :value="ch">A{{ ch }}</option>
          </select>
        </div>
        <p class="small txt-dark">
          {{
            $t('settings.elevation.pins', {
              down: settingsStore.pins.elDown ?? '--',
              up: settingsStore.pins.elUp ?? '--'
            })
          }}
          {{
            settingsStore.settings.elHasDAC
              ? $t('settings.elevation.speedDAC', { pin: settingsStore.pins.elSpeed })
              : $t('settings.elevation.speedPWM')
          }}
        </p>
      </div>
    </template>
  </SettingCard>
</template>

<script setup>
import SettingCard from '@/components/settings/SettingCard.vue';
import ToggleSwitch from '@/components/ToggleSwitch.vue';
import { useI18n } from 'vue-i18n';
import { useSettingsStore } from '@/stores/settings';

const { t } = useI18n();
const settingsStore = useSettingsStore();

function toggle() {
  const enable = !settingsStore.settings.elEnabled;
  if (enable && !confirm(t('settings.elevation.confirmEnable'))) {
    return;
  }
  settingsStore.setElevationEnabled(enable);
}
</script>

<style lang="scss" scoped>
.el-row {
  display: grid;
  grid-template-columns: 1fr auto;
  align-items: center;
  gap: 0.5em 1em;
}

select {
  font: inherit;
  min-height: 2.3em;
  min-width: 7em;
  padding: 0.25em 0.6em;
  border: none;
  border-radius: 0.4em;
  color: var(--input-text-color);
  background-color: var(--input-color);

  &:disabled {
    cursor: not-allowed;
    filter: brightness(80%);
  }
}
</style>
