// OpenSvar - open-source Indian instruments
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

// Captured from OpenSvarProcessor::getStateInformation() at 67802875 (v0.1).
// Program 3, Sarod - Bhairavi, with Character changed to 37.5%.
inline constexpr char legacyStateXml[] = R"state(<?xml version="1.0" encoding="UTF-8"?>

<OpenSvar program="3" uiScale="0.8999999761581421">
  <PARAM id="bendRange" value="3.0"/>
  <PARAM id="character" value="0.375"/>
  <PARAM id="decay" value="0.6499999761581421"/>
  <PARAM id="droneFirst" value="0.0"/>
  <PARAM id="droneLevel" value="0.5"/>
  <PARAM id="droneOn" value="1.0"/>
  <PARAM id="droneSpeed" value="4.5"/>
  <PARAM id="glide" value="70.0"/>
  <PARAM id="instrument" value="1.0"/>
  <PARAM id="raga" value="6.0"/>
  <PARAM id="reverbMix" value="0.2199999988079071"/>
  <PARAM id="reverbSize" value="0.6000000238418579"/>
  <PARAM id="sympathetic" value="0.3499999940395355"/>
  <PARAM id="taal" value="0.0"/>
  <PARAM id="taalDrum" value="0.0"/>
  <PARAM id="taalLevel" value="0.699999988079071"/>
  <PARAM id="taalMatra" value="1.0"/>
  <PARAM id="taalOn" value="0.0"/>
  <PARAM id="taalSync" value="0.0"/>
  <PARAM id="taalTempo" value="100.0"/>
  <PARAM id="taalVariation" value="0.25"/>
  <PARAM id="tone" value="0.5"/>
  <PARAM id="tonic" value="0.0"/>
  <PARAM id="tuning" value="1.0"/>
  <PARAM id="vibrato" value="0.1500000059604645"/>
  <PARAM id="volume" value="-3.0"/>
</OpenSvar>)state";
