<template>
  <SettingCard :title="$t('settings.reboot.title')">
    <template #icon>
      <Icon icon="fa-solid fa-power-off"></Icon>
    </template>

    <template #action>
      <button
        class="btn-std-resp bold flex-cc"
        :title="$t('settings.reboot.btnDscr')"
        ref="rebootBtn"
        @click="reboot($event)"
      >
        <span v-if="!waitingForReboot">{{ $t('settings.reboot.btn') }}</span>
        <Icon icon="fa-solid fa-spinner" class="spin" v-else></Icon>
      </button>
    </template>

    <template #content>
      <p class="txt-dark">
        {{ $t('settings.reboot.dscr') }}
      </p>
      <div class="border-box flex-cl gap-half txt-dark">
        <span>{{ $t('settings.reboot.lastBoot') }}:</span>
        <span>{{ lastBootHumanized }}</span>
      </div>
      <div class="border-box flex-vst gap-one" v-if="settingsStore.settings.restartReason">
        <div class="flex-csp gap-one">
          <span class="txt-dark">{{ $t('settings.reboot.reason') }}</span>
          <span class="r-align">
            {{ $t('settings.reboot.reasons.' + settingsStore.settings.restartReason) }}
            <template v-if="settingsStore.settings.restartWifiReason">
              <br />{{ settingsStore.settings.restartWifiReason }}
            </template>
          </span>
        </div>
        <div class="flex-csp gap-one" :title="$t('settings.reboot.stallDscr')">
          <span class="txt-dark">{{ $t('settings.reboot.stall') }}</span>
          <span class="r-align">{{ settingsStore.settings.maxStallMs }} ms ({{ settingsStore.settings.maxStallSection }})</span>
        </div>
        <div class="flex-csp gap-one">
          <span class="txt-dark">{{ $t('settings.reboot.heap') }}</span>
          <span class="r-align">{{ toKB(settingsStore.settings.freeHeap) }} / {{ toKB(settingsStore.settings.minFreeHeap) }} kB</span>
        </div>
      </div>
    </template>
  </SettingCard>
</template>

<script setup>
import { deviceUrl } from '@/basePath';
import SettingCard from '@/components/settings/SettingCard.vue';
import { computed, ref } from 'vue';
import { useRouter } from 'vue-router';
import { useSettingsStore } from '@/stores/settings';
import { useI18n } from 'vue-i18n';

const router = useRouter();
const settingsStore = useSettingsStore();
const { t } = useI18n();

const rebootBtn = ref(null);
const waitingForReboot = ref(false);

function toKB(bytes) {
  return Math.round(bytes / 1024);
}

// Send reboot command to ESP
function reboot() {
  rebootBtn.value.style.width = String(rebootBtn.value.offsetWidth) + 'px';
  waitingForReboot.value = true;
  fetch(deviceUrl('reboot'))
    .then(() => {
      router.push({ name: 'reboot' });
    })
    .catch(() => {
      router.push({ name: 'reboot-failed' });
    });
}

// Get human-friendly time string showing on-time
const lastBootHumanized = computed(() => {
  // Value of on-time is still the placeholder
  if (settingsStore.getOnTimeHumanized === null) {
    return '--';
  }

  // Filter: Remove time unit entries that are zero -> we only want to display what is needed
  // Slice: Only display the two biggest time units
  // Map: Get translated time string, entry: ['timeUnit': value]
  const timeString = Object.entries(settingsStore.getOnTimeHumanized)
    .filter((entry) => entry[1] > 0)
    .slice(0, 2)
    .map((entry) => t('settings.reboot.' + entry[0], entry[1]))
    .join(' ' + t('settings.reboot.and') + ' ');
  
  if (timeString === "") {
    return t('settings.reboot.justNow');
  } else {
    return t('settings.reboot.lastBootWrap', { lastBootString: timeString });
  }
});
</script>
