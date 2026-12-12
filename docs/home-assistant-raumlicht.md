# Raumlicht über Home Assistant dimmen

Tasten auf der Seite „Tasten“ können einen Raumlicht-Wert haben („Aus“ oder 1–100 %).
Beim Drücken schickt der Controller per MQTT `{"brightness": N}` an `<MQTT-Topic>/room`
(Standard `dmxcontroller/room`, nicht retained). Home Assistant dimmt damit die Raumlampen.

**Zurück zum Zustand von vorher:** Beim ersten Dimmen kommt `"snapshot": true` mit – Home
Assistant merkt sich dann vorher den Zustand der Lampen (Szene `scene.raumlicht_vorher`).
Tippst du die leuchtende Taste erneut an (oder lässt eine Halte-Taste los), schickt der
Controller `{"restore": true}`, und die Lampen gehen in genau diesen Zustand zurück – auch wenn
er vorher am Schalter oder in Home Assistant eingestellt wurde. Wechselst du direkt von einer
Raumlicht-Taste zur nächsten, bleibt die erste Momentaufnahme gültig.

**Einrichten:** In Home Assistant unter *Einstellungen → Automationen → Neue Automation →
⋮ → In YAML bearbeiten* den folgenden Text einfügen, `light.wohnzimmer` (zweimal bzw. dreimal)
durch die eigenen Lampen ersetzen und speichern. Wurde das MQTT-Topic im Controller geändert,
auch `topic` anpassen.

```yaml
alias: Raumlicht vom DMX-Controller
mode: queued
trigger:
  - platform: mqtt
    topic: dmxcontroller/room
action:
  - choose:
      # Taste erneut angetippt: Zustand von vor dem Dimmen wiederherstellen
      - conditions: "{{ trigger.payload_json.restore is defined }}"
        sequence:
          - service: scene.turn_on
            target: { entity_id: scene.raumlicht_vorher }
            data: { transition: 2 }
    default:
      # erstes Dimmen: vorher den Zustand der Lampen merken
      - if: "{{ trigger.payload_json.snapshot is defined }}"
        then:
          - service: scene.create
            data:
              scene_id: raumlicht_vorher
              snapshot_entities: [light.wohnzimmer]   # ← eigene Lampen eintragen
      - if: "{{ trigger.payload_json.brightness | int == 0 }}"
        then:
          - service: light.turn_off
            target: { entity_id: light.wohnzimmer }
            data: { transition: 2 }
        else:
          - service: light.turn_on
            target: { entity_id: light.wohnzimmer }
            data:
              brightness_pct: "{{ trigger.payload_json.brightness | int }}"
              transition: 2
```

Die Momentaufnahme lebt nur bis zum Neustart von Home Assistant; ein „restore“ danach tut nichts.

Außerdem erscheint jede belegte Einrast-Taste in Home Assistant als Knopf am Gerät
„DMX Controller“, und der Sensor „Aktive Taste“ zeigt, welche Taste gerade leuchtet.
