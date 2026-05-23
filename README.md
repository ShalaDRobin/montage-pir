# SecureHome IoT — Montage PIR

Security study of an ESP32 PIR motion detection system over MQTT.

## Structure

| Folder | Description |
|--------|-------------|
| `montage-securise/` | Secure version — EMQX Cloud, TLS, Auth, ACL |
| `montage-vulnerable/` | Vulnerable version — HiveMQ Public, no security |

## Study Summary

This project demonstrates the impact of missing security measures
on an IoT system by comparing two configurations of the same
PIR sensor circuit:

- **Vulnerable**: HiveMQ public broker, port 1883, no credentials,
  no encryption, no ACL — 10 vulnerabilities demonstrated
- **Secure**: EMQX Cloud, port 8883 TLS, authentication, ACL,
  rate limiting, payload validation, watchdog, LWT