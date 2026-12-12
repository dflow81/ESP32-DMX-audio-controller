# Raumlicht über Home Assistant dimmen

Tasten auf der Seite „Tasten“ können einen Raumlicht-Wert haben („Aus“ oder 1–100 %).
Beim Drücken schickt der Controller per MQTT `{"brightness": N}` an `<MQTT-Topic>/room`
(Standard `dmxcontroller/room`, nicht retained). Home Assistant dimmt damit die Raumlampen.

**Einrichten:** In Home Assistant unter *Einstellungen → Automationen → Neue Automation →
⋮ → In YAML bearbeiten* den folgenden Text einfügen, `light.wohnzimmer` durch die eigenen
Lampen ersetzen und speichern. Wurde das MQTT-Topic im Controller geändert, auch `topic` anpassen.

```yaml
alias: Raumlicht vom DMX-Controller
mode: restart
trigger:
  - platform: mqtt
    topic: dmxcontroller/room
action:
  - if: "{{ trigger.payload_json.brightness | int == 0 }}"
    then:
      - service: light.turn_off
        target: { entity_id: light.wohnzimmer }   # ← eigene Lampen eintragen
        data: { transition: 2 }
    else:
      - service: light.turn_on
        target: { entity_id: light.wohnzimmer }
        data:
          brightness_pct: "{{ trigger.payload_json.brightness | int }}"
          transition: 2
```

Außerdem erscheint jede belegte Einrast-Taste in Home Assistant als Knopf am Gerät
„DMX Controller“, und der Sensor „Aktive Taste“ zeigt, welche Taste gerade leuchtet.
