from uuid import uuid4

from django.core.validators import MaxValueValidator, MinValueValidator
from django.db import models

from iam.models import Organization


class Device(models.Model):
    name = models.CharField(max_length=255)
    model = models.CharField(max_length=255, blank=True, null=True)
    brand = models.CharField(max_length=255, blank=True, null=True)
    serial_number = models.CharField(max_length=255, blank=True, null=True)
    identifier = models.UUIDField(default=uuid4, unique=True)
    organization = models.ForeignKey(to=Organization, on_delete=models.CASCADE)
    is_active = models.BooleanField(default=True)
    mqtt_user = models.CharField(max_length=64)
    mqtt_password = models.CharField(max_length=64)
    latitude = models.DecimalField(
        max_digits=9,
        decimal_places=6,
        validators=[MinValueValidator(-90.0), MaxValueValidator(90.0)],
        default=0,
    )
    # Longitude ranges from -180 to 180 degrees
    longitude = models.DecimalField(
        max_digits=10,
        decimal_places=6,
        validators=[MinValueValidator(-180.0), MaxValueValidator(180.0)],
        default=0,
    )

    def __str__(self):
        return f"{self.name} <{self.organization.identifier.hex}.{self.identifier.hex}>"

    @property
    def location(self):
        return [self.latitude, self.longitude]

    @property
    def mqtt_topic(self):
        return f"mqtt.{self.organization.identifier.hex}.{self.identifier.hex}"
