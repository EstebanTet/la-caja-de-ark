import glob,os,shutil,sys,numpy as np
from PIL import Image
os.makedirs('crudo',exist_ok=True)
for f in glob.glob('crudo/*'): os.remove(f)
for f in sorted(glob.glob(sys.argv[1]+'/*.webp')): np.asarray(Image.open(f).convert('RGBA')).tofile('crudo/'+os.path.basename(f)[:-4]+'rgba')
shutil.copy(sys.argv[1]+'/lugares.bin','crudo/')
