# Calibre device driver for the MindReset Read Pico running the Pico Page firmware.
# Install: Calibre > Preferences > Plugins > Load plugin from file > PicoPageReadPico.zip, then restart Calibre.
# On the reader choose "USB transfer"; Calibre detects it and "Send to device" copies books into Books/.
from calibre.devices.usbms.driver import USBMS


class PicoPageReadPico(USBMS):
    name = 'Pico Page (Read Pico) Device Interface'
    gui_name = 'ocean read pico'
    description = 'Send books to a MindReset Read Pico running Pico Page'
    author = 'ocean1791'
    supported_platforms = ['windows', 'osx', 'linux']
    version = (1, 0, 0)
    minimum_calibre_version = (5, 0, 0)

    # Pico Page reads EPUB and TXT. Calibre converts other formats to EPUB before sending.
    FORMATS = ['epub', 'txt']

    # TinyUSB mass-storage defaults of the Pico Page firmware: Espressif VID, MSC-only PID.
    VENDOR_ID = [0x303A]
    PRODUCT_ID = [0x4002]
    BCD = None

    # SCSI inquiry strings reported by the firmware ("PicoPage", "TF Card").
    VENDOR_NAME = ['OCEAN', 'PICOPAGE']
    WINDOWS_MAIN_MEM = ['READ_PICO', 'TF_CARD']
    OSX_MAIN_MEM = 'ocean read pico Media'
    MAIN_MEMORY_VOLUME_LABEL = 'Read Pico'

    EBOOK_DIR_MAIN = 'Books'
    SUPPORTS_SUB_DIRS = True
    # Keep one folder per series/author is left to the user's save template; default is flat.
    SCAN_FROM_ROOT = False
    MUST_READ_METADATA = False
    SUPPORTS_USE_AUTHOR_SORT = False
