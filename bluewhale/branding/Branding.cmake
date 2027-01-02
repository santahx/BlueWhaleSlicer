# Gibt dem Programm einen eigenen Namen und eigene Bilder, ohne resources/ zu veraendern: gearbeitet wird mit einer
# umgefaerbten Kopie im Bauordner. SLIC3R_APP_NAME bleibt "OrcaSlicer", weil es im G-Code-Kopf steht und
# Druckerdienste (Moonraker) und Orca selbst daran erkennen, wie sie Zeit und Verbrauch lesen.
# SLIC3R_APP_KEY bestimmt den Einstellungsordner: so beruehrt BlueWhaleSlicer ein installiertes Orca nicht.
set(SLIC3R_APP_KEY "BlueWhaleSlicer")
# Eigene Versionsnummer: zu sehen im Programm, und damit vergleicht die Suche nach Updates die Releases (Tag v1.0).
# SoftFever_VERSION bleibt die Nummer von Orca, weil Projektdateien und Profile sie brauchen.
set(BLUEWHALE_VERSION "1.0")
find_program(BLUEWHALE_PYTHON NAMES python3 python)
if (BLUEWHALE_PYTHON)
    set(_bw_src "${CMAKE_CURRENT_SOURCE_DIR}/resources")
    set(_bw_dst "${CMAKE_CURRENT_BINARY_DIR}/bluewhale-resources")
    set(_bw_cmd ${BLUEWHALE_PYTHON} "${CMAKE_CURRENT_SOURCE_DIR}/bluewhale/branding/marke.py" resources "${_bw_src}" "${_bw_dst}")
    execute_process(COMMAND ${_bw_cmd} RESULT_VARIABLE _bw_res)
    if (_bw_res EQUAL 0)
        set(SLIC3R_RESOURCES_DIR "${_bw_dst}")
        add_custom_target(bluewhale_resources ALL COMMAND ${_bw_cmd} COMMENT "BlueWhaleSlicer: resources abgleichen")
        # Das Programmziel entsteht erst spaeter. Ohne die Abhaengigkeit bliebe die Kopie bei "build OrcaSlicer" alt.
        cmake_language(DEFER CALL add_dependencies OrcaSlicer bluewhale_resources gettext_po_to_mo)
    else ()
        message(WARNING "marke.py ist gescheitert, es bleiben die Bilder von OrcaSlicer")
    endif ()
else ()
    message(WARNING "Python fehlt, es bleiben die Bilder von OrcaSlicer")
endif ()
