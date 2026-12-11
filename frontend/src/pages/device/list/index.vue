<template>
  <q-page class="list-devices-page">
    <div class="subheader" style="padding-bottom: 0">
      <div class="subheader--title">
        <span class="text-h4">Devices</span>
        <q-btn color="primary" no-caps label="New Device" :to="{ name: 'create-device' }"/>
      </div>
      <q-input outlined dense :modelValue="filter" @update:modelValue="filterRows" :debounce="300">
        <template v-slot:append>
          <q-icon v-if="filter !== ''" name="close" @click="filter = ''" class="cursor-pointer" />
          <q-icon name="search" />
        </template>
      </q-input>
        <div class="q-my-none q-mx-none q-px-none q-pb-none q-pt-sm" style="max-width: 300px">
          <q-tabs v-model="tab" inline-label class="">
            <q-route-tab name="list" icon="mdi-list-box-outline" label="List View" :to="{ hash: '#list' }"/>
              <q-route-tab name="map" icon="mdi-map-marker" label="Map View" :to="{ hash: '#map'}"/>
          </q-tabs>
        </div>
    </div>
    <div class="column" v-if="tab === 'map'">
      <div class="col column map-container">
          <!-- Controls to show dynamic changes -->
          <div class="col-auto map-controls q-pt-md">
            <button class="q-btn" @click="addRandomMarker">Add Dynamic Pin</button>
          </div>

          <!-- Leaflet Map Container -->
          <div style="height: calc(100vh - 50px - 20px - 40px - 157px - 52px - 15px) ; width: 100%;">
            <l-map ref="map" v-model:zoom="mapConfig.zoom" :center="mapConfig.center" :use-global-leaflet="false" @ready="onMapReady">
              <l-tile-layer :url="mapConfig.currentTileUrl" layer-type="base" name="OpenStreetMap Layer" />
              <l-marker
                v-for="device in devices"
                :key="device.identifier"
                :lat-lng="device.location"
                @click="loadDeviceMetrics(device.identifier)"
              >
                <l-icon :icon-size="[60,60]" class-name="my-custom-div-icon">
                  <div class="bg-primary text-white text-center">{{ device.name }}</div>
                    <q-icon name="mdi-space-station" size="md" :class="device.is_active ? 'text-primary' : ''"/>
                </l-icon>
                <l-popup :options="{ className: 'custom-flex-popup' }">
                  <div class="flex column">
                    <div class="text-h6 q-pb-md">{{ device.name }} - {{ device.organization }}</div>
                    <div class="q-pb-sm">Last Measure: {{ mapConfig.openDevices[device.identifier]?.last_probe }}</div>
                    <q-list v-if="mapConfig.openDevices[device.identifier]">
                      <q-item class="flex q-px-none q-py-xs" style="min-height: 0" v-for="sensor in mapConfig.openDevices[device.identifier].sensors" :key="sensor.name">
                        <q-item-section><span>{{ sensor.description }}&nbsp;({{ sensor.name }}): <b>{{sensor.value}}</b>&nbsp;{{ sensor.unit }}</span></q-item-section>
                      </q-item>
                    </q-list>

                  </div>
                </l-popup>
              </l-marker>

            </l-map>
          </div>
      </div>
    </div>
    <q-table
      :rows="devices"
      :columns="columns"
      :pagination="pagination"
      @request="getList"
      v-else
    >
      <template v-slot:body-cell-is_active="props">
        <q-td :props="props">
          <q-icon name="mdi-check" v-if="props.row.is_active" color="green" size="24px"/>
          <q-icon name="mdi-close" v-else color="red" size="24px"/>
        </q-td>
      </template>
      <template v-slot:body-cell-actions="props">
        <q-td :props="props">
            <span class="q-mr-sm">
              <q-icon @click="viewDevice(props.row)" class="detail-btn" name="mdi-leak" size="24px"/>
              <q-tooltip>Sensors Dashboard</q-tooltip>
            </span>
            <span class="q-mr-sm">
              <q-icon class="edit-btn" name="mdi-pencil-box" size="24px"/>
              <q-tooltip>Edit</q-tooltip>
            </span>
            <span>
              <q-icon class="delete-btn" name="mdi-delete" size="22px" @click="deleteDevice(props.row)"/>
              <q-tooltip>Delete</q-tooltip>
            </span>
        </q-td>
      </template>
    </q-table>
  </q-page>
</template>
<script>
import { defineComponent } from 'vue';
import L from 'leaflet';
import { LMap, LTileLayer, LMarker, LPopup, LIcon } from "@vue-leaflet/vue-leaflet";
import iconRetinaUrl from 'leaflet/dist/images/marker-icon-2x.png'
import iconUrl from 'leaflet/dist/images/marker-icon.png'
import shadowUrl from 'leaflet/dist/images/marker-shadow.png'

// Delete internal default getIconUrl method
delete L.Icon.Default.prototype._getIconUrl

// Merge new imported assets into Leaflet default options
L.Icon.Default.mergeOptions({
  iconRetinaUrl,
  iconUrl,
  shadowUrl,
});


const columns = [
  { name: 'name', label: 'Name', field: 'name', sortable: true, align: 'left' },
  { name: 'identifier', label: 'ID', field: 'identifier', sortable: false, align: 'center' },
  { name: 'organization', label: 'Organization', field: 'organization', sortable: true, align: 'center' },
  { name: 'is_active', label: 'Enabled', field: 'is_active', sortable: true, align: 'center' },
  { name: 'sensors', label: '# Sensors', field: 'sensors', sortable: false, align: 'center' },
  { name: 'actions', label: '', field: 'identifier', sortable: false, align: 'center' },
]


export default defineComponent({
  name: 'list-devices',
  components: {
    LMap, LTileLayer, LMarker, LPopup, LIcon,
  },
  data() {
    return {
      devices: [],
      columns,
      page: 0,
      filter: '',
      pagination: {
        descending: true,
        page: 1,
        rowsPerPage: 100,
        rowsNumber: 0,
      },
      tab: "list",
      mapConfig: {
        zoom: 25,
        center: [-28.950898, -49.466924],
        currentTileUrl: 'https://{s}.tile.openstreetmap.org/{z}/{x}/{y}.png',
        markers: [
          // { id: 1, name: "ARUM 01", coordinates: [-28.950898, -49.466924] },
        ],
        icon: {
          iconUrl: '/images/marker-icon.png',
          iconRetinaUrl: '/images/marker-icon-2x.png',
          shadowUrl: '/images/marker-shadow.png',
        },
        openDevices: {},
      },
    };
  },
  created() {
    this.getList();
  },
  methods: {
    onMapReady(leafletMapInstance) {
      // Store a non-reactive reference to the raw Leaflet object on 'this'
      this.leafletMap = leafletMapInstance

      this.devices.forEach((device) => {
        this.mapConfig.markers.push({
          id: device.identifier,
          name: device.name,
          coordinates: device.location,
        });
      });

      this.$nextTick(() => {
        setTimeout(() => {
          this.leafletMap.invalidateSize()
        }, 100)
      })
    },
    triggerResize() {
      if (this.leafletMap) {
        this.leafletMap.invalidateSize()
      }
    },
    async loadDeviceMetrics(deviceId) {
      if (!this.mapConfig.openDevices[deviceId]) {
        const response = await this.$api.get(`device/${deviceId}/overview`);
        if (response.status === 200) {
          this.mapConfig.openDevices[deviceId] = response.data;
        }
      }
    },
    async getList(options) {
      const response = await this.$api.get('devices', {
        params: {
          q: options?.filter || this.filter,
          page: options?.pagination?.page || 1
        }
      });
      if (response.status === 200) {
        this.devices = response.data.results;
        this.pagination.rowsNumber = response.data.count;
      }
    },
    filterRows(filter) {
      this.filter = filter ?? this.filter;
      this.getList();
    },
    async deleteDevice(row) {
      const response = await this.$api.delete(`device/${row.identifier}`);
      if (response.status === 204) {
        this.getList();
        this.$q.notify({
          type: 'positive',
          message: `Device ${row.name} deleted successfully`,
        });
      }
    },
    viewDevice(row) {
      this.$router.push({ name: 'view-device', params: { deviceId: row.identifier } });
    },
    addRandomMarker() {
      const nextId = this.mapConfig.markers.length + 1;
      const randomLat = this.mapConfig.center[0] + (Math.random() - 0.5) * 0.02;
      const randomLng = this.mapConfig.center[1] + (Math.random() - 0.5) * 0.02;

      this.mapConfig.markers.push({
        id: nextId,
        name: `Dynamic Pin #${nextId}`,
        coordinates: [randomLat, randomLng]
      });
    }
  },
});
</script>
<style lang="scss">
.list-devices-page {
  .q-table__container {
    margin-top: 40px;
  }

  .detail-btn {
    color: black;

    &:hover {
      color: $primary;
    }
  }

}
.map-container {
  font-family: sans-serif;
  display: block;
  position: relative;

}

.map-controls {
  margin-bottom: 15px;
  display: flex;
  gap: 10px;
}

.map-button {
  padding: 8px 12px;
  cursor: pointer;
  background-color: #42b883;
  color: white;
  border: none;
  border-radius: 4px;
}

.map-button:hover {
  background-color: #35495e;
}

.leaflet-popup {
  width: max-content !important;
}

/* 2. Remove the rigid max-width default restrictions */
.leaflet-popup-content-wrapper,
.leaflet-popup-content {
  width: 300px !important; /* Set your explicit desired width here */
  /* Or use width: 100% !important; if you prefer it sizing responsively */
}
</style>
