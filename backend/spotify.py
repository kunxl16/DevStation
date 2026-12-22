import asyncio
import json
import unicodedata
from winrt.windows.media.control import GlobalSystemMediaTransportControlsSessionManager as Manager

def lcd_text(value):
    return unicodedata.normalize('NFKD', value).encode('ascii', 'ignore').decode('ascii')

async def main():
    manager = await Manager.request_async()
    for session in manager.get_sessions():
        if 'spotify' not in session.source_app_user_model_id.lower():
            continue
        info = session.get_playback_info()
        state = int(info.playback_status)
        if state not in (4, 5):
            continue
        media = await session.try_get_media_properties_async()
        print(json.dumps({'status': 'PLAYING' if state == 4 else 'PAUSED',
                          'title': lcd_text(media.title), 'artist': lcd_text(media.artist)}))
        return
    print(json.dumps({'status': 'INACTIVE'}))

asyncio.run(main())
