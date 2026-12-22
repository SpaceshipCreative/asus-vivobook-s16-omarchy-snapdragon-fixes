"""V4L2 controls restricted to the built-in S3607NA image sensor."""
import fcntl
import os
from pathlib import Path
import stat
import struct
import contextlib

TREE = Path('/sys/firmware/devicetree/base')
NODE = TREE/'soc@0/cci@ac16000/i2c-bus@1/camera@36'
ISP = Path('/sys/devices/platform/soc@0/acb6000.isp')
LED = Path('/sys/class/leds/white:indicator/brightness')
GAIN = 0x009e0903
EXPOSURE = 0x00980911
DIGITAL = 0x009f0905
DEFAULT = 16
LIMIT = 248


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


def identify():
    require((TREE/'compatible').read_bytes().split(b'\0')[0]==b'asus,vivobook-s16-s3607na', 'wrong board')
    require((NODE/'compatible').read_bytes()==b'ovti,ov02c10\0' and
            (NODE/'leds').read_bytes()==(TREE/'leds/privacy-led/phandle').read_bytes() and
            (NODE/'led-names').read_bytes()==b'privacy\0' and
            int.from_bytes((NODE/'rotation').read_bytes(),'big')==180,'sensor or privacy link mismatch')
    clients = [d.resolve() for d in Path('/sys/bus/i2c/drivers/ov02c10').glob('*-0036')
               if (d/'of_node').resolve()==NODE]
    require(len(clients)==1 and (clients[0]/'driver').resolve().name=='ov02c10', 'wrong sensor')
    nodes = list((clients[0]/'video4linux').glob('v4l-subdev*'))
    require(len(nodes)==1 and (nodes[0]/'name').read_text().strip()=='ov02c10 '+clients[0].name, 'unexpected sensor node')
    return nodes[0], clients[0]/'power/runtime_status'


def idle(power):
    return LED.read_text().strip()=='0' and power.read_text().strip()=='suspended'


def checked_fd(entry,flags):
    fd=os.open('/dev/'+entry.name, flags|os.O_NOFOLLOW|os.O_CLOEXEC)
    try:
        info=os.fstat(fd)
        dev=f'{os.major(info.st_rdev)}:{os.minor(info.st_rdev)}'
        require(stat.S_ISCHR(info.st_mode) and dev==(entry/'dev').read_text().strip() and
                Path('/sys/dev/char',dev).resolve()==entry,'device changed')
        return fd
    except BaseException:
        os.close(fd)
        raise


@contextlib.contextmanager
def control_node():
    entry,power=identify()
    require(idle(power),'sensor already in use')
    fd=checked_fd(entry,os.O_RDWR|os.O_NONBLOCK)
    try:
        require(idle(power),'sensor woke up before controls')
        yield fd
    finally:
        os.close(fd)


def read(fd,key):
    require(key in (EXPOSURE,GAIN,DIGITAL),'invalid control')
    buf=bytearray(struct.pack('Ii',key,0))
    fcntl.ioctl(fd,0xc008561b,buf) # VIDIOC_G_CTRL
    return struct.unpack('Ii',buf)[1]


def write(fd,key,value):
    require((key==GAIN and DEFAULT<=value<=LIMIT) or (key==EXPOSURE and 4<=value<=2320),'unsafe control')
    fcntl.ioctl(fd,0xc008561c,struct.pack('Ii',key,value)) # VIDIOC_S_CTRL
    require(read(fd,key)==value,'unexpected control readback')
