from datetime import datetime, timedelta
from zoneinfo import ZoneInfo

from django.apps import apps
from django.db import transaction
from rest_framework import status
from rest_framework.permissions import IsAuthenticated
from rest_framework.response import Response
from rest_framework.views import APIView
from rest_framework.viewsets import ViewSet

from device.api.serializers import DeviceReadSerializer, DeviceSerializer
from device.models import Device
from message_hub.services import rabbitmq_service
from metereolog.base_views import BaseListView


class DeviceListView(BaseListView):
    serializer_class = DeviceSerializer
    model_class = Device
    filterable_params = ["name", "identifier", "organization__name"]

    def create(self, request):
        serializer = self.serializer_class(data=request.data)
        if not serializer.is_valid():
            return Response(data=serializer.errors, status=status.HTTP_400_BAD_REQUEST)
        with transaction.atomic():
            device = Device.objects.create(
                **serializer.validated_data, organization=request.user.organization, is_active=True
            )
            mqtt_infos = rabbitmq_service.create_user(device.identifier.hex)
            rabbitmq_service.configure_user_permissions(device.identifier.hex, device.mqtt_topic)
            device.mqtt_user, device.mqtt_password = mqtt_infos["username"], mqtt_infos["password"]
            device.save()
        return Response(data={"detail": f"Device {device.name} created successfully"}, status=status.HTTP_201_CREATED)


class DeviceViewSet(ViewSet):
    permission_classes = [IsAuthenticated]
    serializer_class = DeviceReadSerializer

    def retrieve(self, request, device_uid):
        if device := Device.objects.filter(identifier=device_uid).first():
            serializer = self.serializer_class(instance=device)
            return Response(data=serializer.data)
        return Response(status=status.HTTP_404_NOT_FOUND)

    def delete(self, request, device_uid):
        if device := Device.objects.filter(identifier=device_uid).first():
            device.delete()
        return Response(status=status.HTTP_204_NO_CONTENT)



class DeviceMetricsOverview(APIView):
    permission_classes = [IsAuthenticated]

    def get(self, request, device_uid):
        if device := Device.objects.filter(identifier=device_uid).first():
            device_data = {"last_probe": "", "sensors": []}
            last_probe_ts = datetime(2000, 1, 1, 0, 1).astimezone(ZoneInfo("UTC"))
            for sensor in apps.get_model("sensor", "Sensor").objects.filter(device=device, is_active=True):
                last_reading = apps.get_model("sensor", "SensorReading").objects.filter(sensor_uid=sensor.identifier).order_by("-timestamp").first()
                if last_reading:
                    last_reading_ts = last_reading.timestamp
                    if last_reading_ts > last_probe_ts:
                        last_probe_ts = last_reading_ts
                    device_data["sensors"].append({
                        "name": sensor.name,
                        "unit": sensor.unit,
                        "description": sensor.description,
                        "value": last_reading.value,
                    })
                else:
                    device_data["sensors"].append({
                        "name": sensor.name,
                        "unit": sensor.unit,
                        "description": sensor.description,
                        "value": "None",
                    })
            last_probe = last_probe_ts - timedelta(hours=3)
            device_data["last_probe"] = last_probe.strftime("%d/%m/%Y %H:%M:%S")

            return Response(data=device_data)
        return Response(status=status.HTTP_404_NOT_FOUND)

