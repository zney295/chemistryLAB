// From ue5_nextgen: npm install --prefix UnrealProject/Saved/UIAssets --ignore-scripts lucide-static@1.96.0 @resvg/resvg-js@2.6.2
const fs = require('node:fs');
const path = require('node:path');
const root = path.resolve(__dirname,'../UnrealProject');
const modules = path.join(root,'Saved/UIAssets/node_modules');
const lucide = path.join(modules,'lucide-static');
const {Resvg} = require(path.join(modules,'@resvg/resvg-js'));
const out = path.join(__dirname,'Exports/Catalog');
fs.mkdirSync(out,{recursive:true});
for (const name of ['flask-conical','play','book-open','award','briefcase-business','shopping-bag',
    'settings-2','power','arrow-left','arrow-right','graduation-cap','monitor','volume-2',
    'keyboard','shield-check','mouse','scan','check','droplets','sliders-horizontal','circle-help',
    'microscope','notebook-pen','coins','beaker','move','zoom-in','list-checks','package',
    'hexagon','gift','chevron-right','archive','settings','log-out','atom','house','gem',
    'lock-keyhole','layout-grid','palette','search','flask-round','test-tubes','chevron-left','x',
    'rotate-ccw','heart','zap','book-marked','chart-spline','orbit','target','pause','chart-line',
    'package-open','arrow-up-right']) {
    const svg=fs.readFileSync(path.join(lucide,'icons',name+'.svg'),'utf8').replaceAll('currentColor','#ffffff');
    const png=new Resvg(svg,{fitTo:{mode:'width',value:96}}).render().asPng();
    fs.writeFileSync(path.join(out,'Icon_'+name.replaceAll('-','_')+'.png'),png);
}
fs.copyFileSync(path.join(lucide,'LICENSE'),path.join(root,'Content/Data/Lucide-LICENSE.txt'));
