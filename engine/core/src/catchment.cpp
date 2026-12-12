#include "planet/catchment.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <numeric>
#include <queue>
#include <sstream>
#include <stdexcept>
#include <tuple>
namespace planet {
  namespace {
    Vector3 add(Vector3 a, Vector3 b) {
      return {
        a[0]+b[0], a[1]+b[1], a[2]+b[2]
      };
    }
    Vector3 mul(Vector3 a, double s) {
      return {
        a[0]*s, a[1]*s, a[2]*s
      };
    }
    double dot(Vector3 a, Vector3 b) {
      return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
    }
    Vector3 cross(Vector3 a, Vector3 b) {
      return {
        a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]
      };
    }
    Vector3 unit(Vector3 a) {
      double n=std::sqrt(dot(a, a));
      if (!std::isfinite(n) || n<=0) throw std::invalid_argument("invalid regional frame");
      return mul(a, 1/n);
    }
    bool range(double x, double lo, double hi) {
      return std::isfinite(x) && x>=lo && x<=hi;
    }
    double sum(const std::vector<double>& a) {
      long double v=0;
      for (double x:a) v+=x;
      return static_cast<double>(v);
    }
    std::ostringstream stream() {
      std::ostringstream o;
      o.imbue(std::locale::classic());
      o<<std::setprecision(17);
      return o;
    }
    std::string quote(std::string_view s) {
      std::string out="\"";
      constexpr char hex[]="0123456789abcdef";
      for (unsigned char c:s) {
        if(c=='"' || c=='\\') {
          out+='\\';
          out+=static_cast<char>(c);
        }
        else if (c<32 || c>126) {
          out+="\\u00";
          out+=hex[c>>4];
          out+=hex[c&15];
        }
        else out+=static_cast<char>(c);
      }
      return out+'"';
    }
    void value(std::ostream& o, double v) {
      if(!std::isfinite(v)) throw std::runtime_error("nonfinite regional serialization");
      o<<v;
    }
    void value(std::ostream& o, unsigned v) {
      o<<v;
    }
    void value(std::ostream& o, int v) {
      o<<v;
    }
    void value(std::ostream& o, std::uint64_t v) {
      o<<v;
    }
    void value(std::ostream& o, bool v) {
      o<<(v?"true":"false");
    }
    void value(std::ostream& o, const std::string& v) {
      o<<quote(v);
    }
    template<class T, std::size_t N> void value(std::ostream& o, const std::array<T, N>& a) {
      o<<'[';
      for (std::size_t i=0;i<N;++i) {
        if(i)o<<',';
        value(o, a[i]);
      }
      o<<']';
    }
    template<class T> void value(std::ostream& o, const std::vector<T>& a) {
      o<<'[';
      for (std::size_t i=0;i<a.size();++i) {
        if(i)o<<',';
        value(o, static_cast<T>(a[i]));
      }
      o<<']';
    }
#define FIELD(x) o<<",\"" #x "\":";value(o,r.x)
    void reservoir_arrays(const CatchmentGrid& g, const CatchmentSnapshot& s, std::vector<double>& a, std::vector<double>& z) {
      for (unsigned i=0;i<g.node_area_m2.size();++i) if (g.authored_lake_mask[i]) {
        a.push_back(g.node_area_m2[i]);
        z.push_back(s.ground_z_m[i]);
      }
    }
    void update_ground(const CatchmentGrid& g, CatchmentSnapshot& s) {
      for (unsigned i=0;i<g.node_area_m2.size();++i) s.ground_z_m[i]=s.bedrock_z_m[i]+s.sediment_solid_m3[i]/g.node_area_m2[i];
    }
    void update_lake(const CatchmentGrid& g, CatchmentSnapshot& s) {
      if (!s.lake)return;
      std::vector<double>a, z;
      reservoir_arrays(g, s, a, z);
      s.lake->capacity_to_spill_m3=lake_capacity(a, z, s.lake->spill_z_m);
      s.lake->level_m=lake_level(a, z, s.lake->stored_water_m3);
    }
    double distance(const CatchmentGrid&g, unsigned a, unsigned b) {
      auto p=g.positions_xy_m[a], q=g.positions_xy_m[b];
      return std::hypot(p[0]-q[0], p[1]-q[1]);
    }
    // Minimax flood heights are routing data, never a change to physical ground.
    void route(const CatchmentRecipe&r, const CatchmentGrid&g, CatchmentSnapshot&s) {
      const auto n=g.node_area_m2.size();
      s.routing_z_m.assign(n, std::numeric_limits<double>::infinity());
      s.routing_rank.assign(n, 0);
      s.receiver_id.assign(n, -3);
      using Entry=std::pair<double, unsigned>;
      std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> queue;
      for (unsigned i=0;i<n;++i) {
        if(g.boundary_type[i]=="ocean" || (s.lake && s.lake->is_closed && g.authored_lake_mask[i])) {
          s.routing_z_m[i]=s.ground_z_m[i];
          queue.emplace(s.routing_z_m[i], i);
        }
      }
      std::vector<bool> done(n, false);
      unsigned rank=0;
      while (!queue.empty()) {
        auto [h, i]=queue.top();
        queue.pop();
        if (done[i] || h!=s.routing_z_m[i])continue;
        done[i]=true;
        s.routing_rank[i]=rank++;
        for (unsigned j:g.neighbors[i]) if (!done[j]) {
          double next=std::max(h, s.ground_z_m[j]);
          if (next<s.routing_z_m[j]) {
            s.routing_z_m[j]=next;
            queue.emplace(next, j);
          }
        }
      }
      if(rank!=n)throw std::runtime_error("regional graph has no represented terminal");
      double maxraise=0;
      long double fill=0;
      for (unsigned i=0;i<n;++i) {
        double raise=s.routing_z_m[i]-s.ground_z_m[i];
        maxraise=std::max(maxraise, raise);
        fill+=g.node_area_m2[i]*raise;
        if(raise>r.routing_tolerance_m && !g.authored_lake_mask[i]) throw std::runtime_error("unsupported depression outside authored reservoir");
        if (g.authored_lake_mask[i]) {
          s.receiver_id[i]=-2;
          continue;
        }
        if(g.boundary_type[i]=="ocean") {
          s.receiver_id[i]=-1;
          continue;
        }
        double best=-std::numeric_limits<double>::infinity();
        int receiver=-3;
        for (unsigned j:g.neighbors[i]) {
          if (std::pair(s.routing_z_m[j], s.routing_rank[j])>=std::pair(s.routing_z_m[i], s.routing_rank[i]))continue;
          double slope=(s.ground_z_m[i]-s.ground_z_m[j])/distance(g, i, j);
          if (slope>best || (slope==best && (receiver<0 || j<static_cast<unsigned>(receiver)))) {
            best=slope;
            receiver=static_cast<int>(j);
          }
        }
        if(receiver<0)throw std::runtime_error("no descending regional receiver");
        s.receiver_id[i]=receiver;
      }
      s.diagnostics.max_routing_raise_m=maxraise;
      s.diagnostics.routing_fill_equivalent_m3=static_cast<double>(fill);
    }
    // Include the virtual lake in the topological graph. Its spill cannot return to itself.
    std::vector<unsigned> topology(const CatchmentGrid&g, const CatchmentSnapshot&s) {
      unsigned n=static_cast<unsigned>(g.node_area_m2.size());
      std::vector<unsigned> indegree(n+1, 0), order;
      auto receiver=[&](unsigned i)->int {
        if (i==n)return s.lake && !s.lake->is_closed?s.lake->spill_receiver_id:-1;
        return s.receiver_id[i]==-2?static_cast<int>(n):s.receiver_id[i];
      };
      for (unsigned i=0;i<=n;++i) {
        int j=receiver(i);
        if (j>=0)++indegree[j];
      }
      std::priority_queue<unsigned, std::vector<unsigned>, std::greater<unsigned>>q;
      for (unsigned i=0;i<=n;++i)if (!indegree[i])q.push(i);
      while (!q.empty()) {
        unsigned i=q.top();
        q.pop();
        order.push_back(i);
        int j=receiver(i);
        if (j>=0 && --indegree[j]==0)q.push(static_cast<unsigned>(j));
      }
      if(order.size()!=n+1)throw std::runtime_error("cyclic regional reservoir/receiver graph");
      return order;
    }
    void areas(const CatchmentGrid&g, CatchmentSnapshot&s, const std::vector<unsigned>&order) {
      unsigned n=static_cast<unsigned>(g.node_area_m2.size());
      auto a=g.node_area_m2;
      a.push_back(0);
      for (unsigned i:order) {
        int j=i==n?(s.lake && !s.lake->is_closed?s.lake->spill_receiver_id:-1):s.receiver_id[i];
        if (j==-2)j=static_cast<int>(n);
        if (j>=0)a[j]+=a[i];
      }
      a.pop_back();
      s.drainage_area_m2=std::move(a);
    }
    void ledgers(const CatchmentRecipe&r, const CatchmentGrid&g, CatchmentSnapshot&s) {
      auto&w=s.water_ledger;
      auto&v=s.solid_ledger;
      w.present_storage_m3=s.lake?s.lake->stored_water_m3:0;
      w.residual_m3=w.initial_storage_m3+w.precipitation_m3+w.boundary_inflow_m3 -w.infiltration_export_m3-w.ocean_export_m3-w.present_storage_m3;
      long double rock=0, sediment=0;
      for (unsigned i=0;i<g.node_area_m2.size();++i) {
        if(!std::isfinite(s.ground_z_m[i]) || s.sediment_solid_m3[i]<0 || s.bedrock_z_m[i]<g.base_z_m[i]-1e-9) throw std::runtime_error("invalid regional material inventory");
        rock+=g.node_area_m2[i]*(s.bedrock_z_m[i]-g.base_z_m[i]);
        sediment+=s.sediment_solid_m3[i];
      }
      v.present_bedrock_m3=static_cast<double>(rock);
      v.present_sediment_m3=static_cast<double>(sediment);
      v.residual_m3=v.initial_bedrock_m3+v.initial_sediment_m3+v.boundary_inflow_m3-v.export_m3 -v.present_bedrock_m3-v.present_sediment_m3;
      const double ws=std::max(1.0, w.initial_storage_m3+w.precipitation_m3+w.boundary_inflow_m3);
      const double vs=std::max(1.0, v.initial_bedrock_m3+v.initial_sediment_m3+v.boundary_inflow_m3);
      if(std::abs(w.residual_m3)>r.ledger_relative_tolerance*ws || std::abs(v.residual_m3)>r.ledger_relative_tolerance*vs) throw std::runtime_error("regional material ledger tolerance exceeded");
      s.diagnostics.max_water_residual_m3=std::max(s.diagnostics.max_water_residual_m3, std::abs(w.residual_m3));
      s.diagnostics.max_solid_residual_m3=std::max(s.diagnostics.max_solid_residual_m3, std::abs(v.residual_m3));
    }
    void depths(const CatchmentGrid&g, CatchmentSnapshot&s) {
      s.water_depth_m.resize(g.node_area_m2.size());
      for(unsigned i=0;i<s.water_depth_m.size();++i) s.water_depth_m[i]=g.authored_lake_mask[i]?std::max(0.0,s.lake->level_m-s.ground_z_m[i]): (g.boundary_type[i]=="ocean"?std::max(0.0,g.sea_level_m-s.ground_z_m[i]):0);
    }
  }
  // namespace
  CatchmentRecipe catchment_preset(std::string_view name) {
    CatchmentRecipe r;
    r.case_name=name;
    if(name=="plane") {
      r.erosion_m_per_year=0;
      r.initial_sediment_m=0;
      r.coastal_depth_m=0;
      r.coastal_retention_fraction=0;
    }
    else if(name=="closed-basin") {
      r.rain_m_per_year=0.0001;
      r.erosion_m_per_year=0;
      r.lake_floor_m=0;
      r.initial_sediment_m=0;
    }
    else if(name=="lake-spill") {
      r.rain_m_per_year=0.01;
      r.erosion_m_per_year=0.001;
      r.initial_sediment_m=0;
    }
    else if(name!="mountain-coast")throw std::invalid_argument("unknown catchment case");
    return r;
  }
  std::optional<std::string> validate(const CatchmentRecipe&r) {
    if(r.case_name!="mountain-coast" && r.case_name!="plane" && r.case_name!="closed-basin" && r.case_name!="lake-spill")return "unknown catchment case";
    if(r.resolution!=16 && r.resolution!=32 && r.resolution!=64)return "resolution must be 16,32,64";
    if(r.steps<1 || r.steps>32 || (r.resolution+1)*(r.resolution+1)*(r.steps+1)>40000)return "regional saved-node work limit exceeded";
    if(r.source_cell < -1 || !range(r.width_m,8000,64000) || !range(r.dt_years,0.001,250))return "invalid regional coordinates, epoch or timestep";
    if(!range(r.rain_m_per_year,0,10) || !range(r.erosion_m_per_year,0,1) || !range(r.runoff_fraction,0,1))return "invalid regional forcing";
    if(!range(r.discharge_reference_m3_s,0.001,1e6) || !range(r.discharge_exponent,0,1) || !range(r.slope_exponent,1,2) || !range(r.transport_coefficient,0,1))return "invalid sediment transport coefficients";
    if(!range(r.initial_sediment_m,0,100) || !range(r.bedrock_inventory_m,0.001,100000) || !range(r.relief_m,1,10000) || !range(r.transverse_relief_m,0,20000) || !range(r.coastal_depth_m,0,1000) || !range(r.plane_slope,0.0001,0.2))return "invalid terrain conditioning";
    if(!range(r.lake_center_u,0.3,0.7) || !range(r.lake_center_v,0.3,0.7) || !range(r.lake_radius_fraction,0.1,0.25) || !range(r.lake_floor_m,-1000,10000) || !range(r.lake_bowl_rise_m,1,1000) || !range(r.initial_lake_water_m3,0,1e14))return "invalid lake conditioning";
    if(!range(r.coastal_retention_fraction,0,1) || !range(r.max_ground_change_m,0.001,10) || !range(r.receiver_drop_fraction,0.01,0.25) || !range(r.routing_tolerance_m,1e-10,1e-7) || !range(r.ledger_relative_tolerance,1e-14,1e-10))return "invalid regional numerical bounds";
    if(r.max_internal_steps<1 || r.max_internal_steps>4096 || r.max_node_work<1000 || r.max_node_work>20000000 || r.inflows.size()>16)return "invalid regional internal work bound";
    for(auto&p:r.inflows) if(p.node_id>=(r.resolution+1)*(r.resolution+1) || !range(p.water_m3_s,0,1e6) || !range(p.solid_m3_s,0,1e3) || (p.solid_m3_s>0 && p.water_m3_s==0))return "invalid regional inflow port";
    return std::nullopt;
  }
  double lake_capacity(const std::vector<double>&a, const std::vector<double>&z, double level) {
    if(a.empty() || a.size()!=z.size() || !std::isfinite(level))throw std::invalid_argument("invalid lake hypsometry");
    long double result=0;
    for (unsigned i=0;i<a.size();++i) {
      if(!std::isfinite(a[i]) || a[i]<=0 || !std::isfinite(z[i]))throw std::invalid_argument("invalid lake hypsometry");
      result+=a[i]*std::max(0.0, level-z[i]);
    }
    double v=static_cast<double>(result);
    if(!std::isfinite(v))throw std::invalid_argument("lake capacity overflow");
    return v;
  }
  double lake_level(const std::vector<double>&a, const std::vector<double>&z, double volume) {
    (void)lake_capacity(a, z, 0);
    if(!std::isfinite(volume) || volume<0)throw std::invalid_argument("invalid lake water volume");
    std::vector<unsigned>order(a.size());
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](unsigned i, unsigned j) {
      return std::pair(z[i], i)<std::pair(z[j], j);
    });
    long double wetarea=0, remaining=volume;
    double level=z[order[0]];
    for (unsigned i:order) {
      long double needed=wetarea*(z[i]-level);
      if (needed>remaining)return level+static_cast<double>(remaining/wetarea);
      remaining-=needed;
      level=z[i];
      wetarea+=a[i];
    }
    double out=level+static_cast<double>(remaining/wetarea);
    if(!std::isfinite(out))throw std::invalid_argument("lake level overflow");
    return out;
  }
  CatchmentHistory compile_catchment(const GlobalHistory&parent, const CatchmentRecipe&input) {
    if (auto error=validate(input))throw std::invalid_argument(*error);
    if (auto error=validate(parent.recipe))throw std::invalid_argument(*error);
    if(parent.recipe_id!=global_recipe_fingerprint(parent.recipe) || input.epoch_index>=parent.snapshots.size()) throw std::invalid_argument("regional parent identity or selected epoch mismatch");
    const auto&epoch=parent.snapshots[input.epoch_index];
    if(epoch.index!=input.epoch_index || epoch.cells.size()!=parent.mesh.faces.size() || epoch.time_myr!=input.epoch_index*parent.recipe.dt_myr || epoch.elapsed_seconds!=epoch.time_myr*seconds_per_myr) throw std::invalid_argument("invalid selected global epoch");
    unsigned source=input.source_cell<0?0:static_cast<unsigned>(input.source_cell);
    if (input.source_cell<0) for (unsigned i=1;i<epoch.cells.size();++i) if (epoch.cells[i].continental_fraction>epoch.cells[source].continental_fraction)source=i;
    if(source>=epoch.cells.size() || source>=parent.mesh.cell_centroid_unit.size())throw std::invalid_argument("invalid selected global cell");
    const auto&cell=epoch.cells[source];
    if(cell.id!=source || !range(cell.continental_fraction,-1e-12,1+1e-12) || !range(cell.thickness_m,1,1e7) || !range(cell.mean_age_myr,0,10000) || cell.plate_id>=parent.plates.size() || cell.dominant_packet_id>=parent.packets.size()) throw std::invalid_argument("invalid selected global material metadata");
    CatchmentHistory h;
    h.recipe=input;
    h.recipe.source_cell=static_cast<int>(source);
    h.global_recipe_id=parent.recipe_id;
    h.global_recipe=global_recipe_json(parent.recipe);
    h.global_cell=cell;
    h.global_time_myr=epoch.time_myr;
    h.global_elapsed_seconds=epoch.elapsed_seconds;
    const auto&r=h.recipe;
    auto&g=h.grid;
    g.resolution=r.resolution;
    auto&f=h.frame;
    f.up_unit=unit(parent.mesh.cell_centroid_unit[source]);
    f.east_unit=unit(cross(std::abs(f.up_unit[2])<0.99?Vector3 {
      0, 0, 1
    }
    :Vector3 {
      1, 0, 0
    },
    f.up_unit));
    f.north_unit=unit(cross(f.up_unit, f.east_unit));
    f.origin_planet_m=mul(f.up_unit, parent.recipe.radius_m);
    double d2=r.width_m*r.width_m/2;
    f.planar_radial_offset_bound_m=d2/(std::sqrt(parent.recipe.radius_m*parent.recipe.radius_m+d2)+parent.recipe.radius_m);
    unsigned N=r.resolution, n=(N+1)*(N+1);
    double dx=r.width_m/N;
    CatchmentSnapshot s;
    s.ground_z_m.resize(n);
    s.bedrock_z_m.resize(n);
    s.sediment_solid_m3.resize(n);
    s.lake_id.assign(n, -1);
    s.discharge_m3_s.assign(n, 0);
    s.sediment_flux_m3_s.assign(n, 0);
    g.node_area_m2.assign(n, 0);
    g.neighbors.resize(n);
    g.protected_rim.assign(n, false);
    bool haslake=r.case_name=="closed-basin" || r.case_name=="lake-spill";
    for (unsigned j=0;j<=N;++j)for (unsigned i=0;i<=N;++i) {
      unsigned k=j*(N+1)+i;
      double u=double(i)/N, v=double(j)/N;
      g.positions_xy_m.push_back( {
        (u-0.5)*r.width_m, (v-0.5)*r.width_m
      });
      double radius2=(u-r.lake_center_u)*(u-r.lake_center_u)+(v-r.lake_center_v)*(v-r.lake_center_v);
      bool lake=haslake && radius2<=r.lake_radius_fraction*r.lake_radius_fraction;
      g.authored_lake_mask.push_back(lake);
      if (lake)s.lake_id[k]=0;
      g.boundary_type.push_back(i==N && r.case_name!="closed-basin"?"ocean":(i==0 || i==N || j==0 || j==N?"closed":"interior"));
      double z=-r.coastal_depth_m+r.relief_m*(1-u)+r.transverse_relief_m*(v-0.5)*(v-0.5)*(1-u);
      if(r.case_name=="plane")z=r.plane_slope*r.width_m*(1-u);
      if(r.case_name=="closed-basin")z=r.lake_floor_m+r.relief_m*radius2;
      else if (lake)z=r.lake_floor_m+r.lake_bowl_rise_m*radius2/(r.lake_radius_fraction*r.lake_radius_fraction);
      s.ground_z_m[k]=z;
      s.bedrock_z_m[k]=z-r.initial_sediment_m;
      g.base_z_m.push_back(s.bedrock_z_m[k]-std::min(r.bedrock_inventory_m, cell.thickness_m));
    }
    const double minimum_radius = parent.recipe.radius_m + *std::min_element(g.base_z_m.begin(), g.base_z_m.end());
    if (minimum_radius <= 0) throw std::invalid_argument("regional bedrock base reaches planet centre");
    f.planar_radial_offset_bound_m = d2 / (std::sqrt(minimum_radius*minimum_radius+d2)+minimum_radius);
    for (unsigned j=0;j<N;++j)for (unsigned i=0;i<N;++i) {
      unsigned a=j*(N+1)+i, b=a+1, c=a+N+1, d=c+1;
      g.triangles.push_back( {
        a, b, d
      });
      g.triangles.push_back( {
        a, d, c
      });
    }
    for (auto t:g.triangles)for (unsigned c=0;c<3;++c) {
      g.node_area_m2[t[c]]+=dx*dx/6;
      unsigned a=t[c], b=t[(c+1)%3];
      g.neighbors[a].push_back(b);
      g.neighbors[b].push_back(a);
    }
    for (auto&neighbors:g.neighbors) {
      std::sort(neighbors.begin(), neighbors.end());
      neighbors.erase(std::unique(neighbors.begin(), neighbors.end()), neighbors.end());
    }
    for (unsigned i=0;i<n;++i)s.sediment_solid_m3[i]=r.initial_sediment_m*g.node_area_m2[i];
    if (haslake) {
      s.lake=CatchmentLake {
      };
      s.lake->is_closed=r.case_name=="closed-basin";
      double rim=std::numeric_limits<double>::infinity();
      int spill=-1;
      for (unsigned i=0;i<n;++i)if (g.authored_lake_mask[i])for (unsigned j:g.neighbors[i])if (!g.authored_lake_mask[j]) {
        g.protected_rim[j]=true;
        if (s.ground_z_m[j]<rim || (s.ground_z_m[j]==rim && (spill<0 || j<static_cast<unsigned>(spill)))) {
          rim=s.ground_z_m[j];
          spill=static_cast<int>(j);
        }
      }
      if(!std::isfinite(rim))throw std::invalid_argument("empty reservoir rim");
      s.lake->spill_z_m=rim;
      s.lake->spill_receiver_id=s.lake->is_closed?-1:spill;
      s.lake->stored_water_m3=r.initial_lake_water_m3;
      update_lake(g, s);
      if(s.lake->stored_water_m3>s.lake->capacity_to_spill_m3)throw std::invalid_argument("initial water exceeds declared reservoir capacity");
    }
    else if(r.initial_lake_water_m3!=0)throw std::invalid_argument("water specified without reservoir");
    route(r, g, s);
    auto order=topology(g, s);
    areas(g, s, order);
    s.water_ledger.initial_storage_m3=r.initial_lake_water_m3;
    long double rock=0;
    for (unsigned i=0;i<n;++i)rock+=g.node_area_m2[i]*(s.bedrock_z_m[i]-g.base_z_m[i]);
    s.solid_ledger.initial_bedrock_m3=static_cast<double>(rock);
    s.solid_ledger.initial_sediment_m3=sum(s.sediment_solid_m3);
    ledgers(r, g, s);
    depths(g, s);
    h.snapshots.push_back(s);
    unsigned attempts=0;
    std::uint64_t work=0;
    for (unsigned output=1;output<=r.steps;++output) {
      CatchmentDiagnostics diagnostics;
      std::vector<double>water_sum(n, 0), solid_sum(n, 0);
      const double start=(output-1)*r.dt_years*seconds_per_year, end=output*r.dt_years*seconds_per_year;
      double time=start;
      while (time<end) {
        double dt=end-time;
        bool accepted=false;
        while (!accepted) {
          if(++attempts>r.max_internal_steps || (work+=n)>r.max_node_work)throw std::length_error("regional internal node-work budget exceeded");
          CatchmentSnapshot next=s;
          std::vector<CatchmentEvent>events;
          std::vector<double> q(n+1, 0), load(n+1, 0), outwater(n, 0), outsolid(n, 0);
          double rain=r.rain_m_per_year/seconds_per_year;
          double infiltr=0;
          for (unsigned i=0;i<n;++i) {
            double fraction=g.authored_lake_mask[i] || g.boundary_type[i]=="ocean"?1:r.runoff_fraction;
            q[i]=g.node_area_m2[i]*rain*fraction;
            infiltr+=g.node_area_m2[i]*rain*(1-fraction);
          }
          double boundarywater=0, boundarysolid=0;
          for (auto&p:r.inflows) {
            q[p.node_id]+=p.water_m3_s;
            load[p.node_id]+=p.solid_m3_s;
            boundarywater+=p.water_m3_s;
            boundarysolid+=p.solid_m3_s;
          }
          // Flow is steady within each frozen-ground subinterval. Split before filling.
          std::vector<double>qrate=q;
          double lake_in=0;
          for (unsigned i:order) {
            int receiver=i==n?(s.lake && !s.lake->is_closed?s.lake->spill_receiver_id:-1):s.receiver_id[i];
            if (i==n) {
              lake_in=qrate[i];
              if (s.lake && s.lake->stored_water_m3<s.lake->capacity_to_spill_m3 && lake_in>0) dt=std::min(dt, (s.lake->capacity_to_spill_m3-s.lake->stored_water_m3)/lake_in);
              if (s.lake && (s.lake->is_closed || s.lake->stored_water_m3<s.lake->capacity_to_spill_m3))continue;
            }
            if (receiver==-2)receiver=static_cast<int>(n);
            if (receiver>=0)qrate[receiver]+=qrate[i];
          }
          if(!std::isfinite(dt) || dt<=0 || time+dt==time)throw std::runtime_error("regional event time underflow");
          for (double&x:q)x*=dt;
          for (double&x:load)x*=dt;
          next.water_ledger.precipitation_m3+=rain*r.width_m*r.width_m*dt;
          next.water_ledger.infiltration_export_m3+=infiltr*dt;
          next.water_ledger.boundary_inflow_m3+=boundarywater*dt;
          next.solid_ledger.boundary_inflow_m3+=boundarysolid*dt;
          double spillvolume=0;
          for (unsigned i:order) {
            if (i==n) {
              if (!next.lake)continue;
              auto&lake=*next.lake;
              double old=lake.stored_water_m3;
              double available=lake.capacity_to_spill_m3-old;
              double retained=std::min(q[i], std::max(0.0, available));
              lake.stored_water_m3+=retained;
              spillvolume=q[i]-retained;
              if(lake.is_closed && spillvolume>r.ledger_relative_tolerance*std::max(1.0,lake.capacity_to_spill_m3)) throw std::runtime_error("closed reservoir exceeds declared mask validity");
              if (lake.is_closed) {
                lake.stored_water_m3+=spillvolume;
                spillvolume=0;
              }
              if (old<lake.capacity_to_spill_m3 && lake.stored_water_m3>=lake.capacity_to_spill_m3) events.push_back( {
                "lake_filled",time,time+dt,-1,retained,0
              });
              if (spillvolume>0) {
                events.push_back( {
                  "lake_spilled",time,time+dt,-1,spillvolume,0
                });
                if (lake.spill_receiver_id>=0)q[lake.spill_receiver_id]+=spillvolume;
                else next.water_ledger.ocean_export_m3+=spillvolume;
              }
              // Perfect lake trapping, distributed over the currently wet lumped nodes.
              update_lake(g, next);
              double wetted=0;
              for (unsigned k=0;k<n;++k)if (g.authored_lake_mask[k] && s.ground_z_m[k]<=next.lake->level_m)wetted+=g.node_area_m2[k];
              if(load[i]>0 && wetted<=0)throw std::runtime_error("lake sediment has no receiving area");
              for (unsigned k=0;k<n;++k)if (g.authored_lake_mask[k] && s.ground_z_m[k]<=next.lake->level_m) next.sediment_solid_m3[k]+=load[i]*g.node_area_m2[k]/wetted;
              next.solid_ledger.deposited_m3+=load[i];
              continue;
            }
            int receiver=s.receiver_id[i];
            double sediment_out=load[i];
            if (receiver==-1) {
              double capacity=std::max(0.0, (g.sea_level_m-s.ground_z_m[i])*g.node_area_m2[i]);
              double retained=std::min(sediment_out*r.coastal_retention_fraction, capacity);
              next.sediment_solid_m3[i]+=retained;
              next.solid_ledger.deposited_m3+=retained;
              sediment_out-=retained;
              next.solid_ledger.export_m3+=sediment_out;
              next.water_ledger.ocean_export_m3+=q[i];
            }
            else if (receiver>=0 && !g.protected_rim[i]) {
              double slope=std::max(0.0, (s.ground_z_m[i]-s.ground_z_m[receiver])/distance(g, i, static_cast<unsigned>(receiver)));
              double capacity=r.transport_coefficient*q[i]*slope;
              if (sediment_out>capacity) {
                double deposit=sediment_out-capacity;
                next.sediment_solid_m3[i]+=deposit;
                next.solid_ledger.deposited_m3+=deposit;
                sediment_out=capacity;
              }
              else if (slope>0 && q[i]>0) {
                double potential=r.erosion_m_per_year/seconds_per_year*std::pow(q[i]/dt/r.discharge_reference_m3_s, r.discharge_exponent)*std::pow(slope, r.slope_exponent)*g.node_area_m2[i]*dt;
                double remove=std::min(potential, capacity-sediment_out);
                double cover=std::min(remove, next.sediment_solid_m3[i]);
                next.sediment_solid_m3[i]-=cover;
                next.solid_ledger.sediment_reentrained_m3+=cover;
                remove-=cover;
                sediment_out+=cover;
                double rockavailable=std::max(0.0, (next.bedrock_z_m[i]-g.base_z_m[i])*g.node_area_m2[i]);
                double erode=std::min(remove, rockavailable);
                next.bedrock_z_m[i]-=erode/g.node_area_m2[i];
                next.solid_ledger.bedrock_eroded_m3+=erode;
                sediment_out+=erode;
                if (remove>rockavailable && rockavailable>0)events.push_back( {
                  "material_exhausted",time,time+dt,static_cast<int>(i),0,erode
                });
              }
            }
            // Protected reservoir rims pass material without erosion or deposition.
            if (receiver==-2)receiver=static_cast<int>(n);
            if (receiver>=0) {
              q[receiver]+=q[i];
              load[receiver]+=sediment_out;
            }
            outwater[i]=q[i];
            outsolid[i]=sediment_out;
          }
          update_ground(g, next);
          double maxchange=0;
          bool stable=true;
          for (unsigned i=0;i<n;++i) {
            double change=std::abs(next.ground_z_m[i]-s.ground_z_m[i]);
            maxchange=std::max(maxchange, change);
            if (change>r.max_ground_change_m)stable=false;
            int j=s.receiver_id[i];
            if (j>=0) {
              double drop=s.ground_z_m[i]-s.ground_z_m[j];
              double paired=change+std::abs(next.ground_z_m[j]-s.ground_z_m[j]);
              if (drop>r.routing_tolerance_m && paired>r.receiver_drop_fraction*drop)stable=false;
            }
          }
          if (!stable) {
            dt*=0.5;
            ++diagnostics.stability_limited_steps;
            continue;
          }
          double displaced=0;
          if (next.lake) {
            update_lake(g, next);
            if (next.lake->stored_water_m3>next.lake->capacity_to_spill_m3) {
              displaced=next.lake->stored_water_m3-next.lake->capacity_to_spill_m3;
              if(next.lake->is_closed && displaced>r.ledger_relative_tolerance*std::max(1.0,next.lake->stored_water_m3)) throw std::runtime_error("closed lake sediment displaces water beyond mask");
              if (!next.lake->is_closed) {
                next.lake->stored_water_m3-=displaced;
                next.water_ledger.ocean_export_m3+=displaced;
                // End-of-substep displacement follows the fixed downstream path without a second incision pass.
                int j=next.lake->spill_receiver_id;
                while (j>=0) {
                  outwater[j]+=displaced;
                  j=s.receiver_id[j];
                }
                if(j==-2)throw std::runtime_error("lake displacement loops back into reservoir");
                events.push_back( {
                  "lake_displacement_spill",time+dt,time+dt,-1,displaced,0
                });
                update_lake(g, next);
              }
            }
          }
          try {
            route(r, g, next);
            (void)topology(g, next);
          }
          catch (const std::runtime_error&) {
            dt*=0.5;
            ++diagnostics.stability_limited_steps;
            continue;
          }
          for (unsigned i=0;i<n;++i) {
            if (next.receiver_id[i]!=s.receiver_id[i])++diagnostics.routing_changed_nodes;
            water_sum[i]+=outwater[i];
            solid_sum[i]+=outsolid[i];
          }
          ++diagnostics.internal_steps;
          diagnostics.max_ground_change_m=std::max(diagnostics.max_ground_change_m, maxchange);
          diagnostics.lake_spill_m3+=spillvolume;
          diagnostics.lake_displacement_spill_m3+=displaced;
          ledgers(r, g, next);
          diagnostics.max_water_residual_m3=std::max(diagnostics.max_water_residual_m3, std::abs(next.water_ledger.residual_m3));
          diagnostics.max_solid_residual_m3=std::max(diagnostics.max_solid_residual_m3, std::abs(next.solid_ledger.residual_m3));
          h.events.insert(h.events.end(), events.begin(), events.end());
          s=std::move(next);
          time+=dt;
          accepted=true;
          order=topology(g, s);
        }
      }
      diagnostics.max_routing_raise_m=s.diagnostics.max_routing_raise_m;
      diagnostics.routing_fill_equivalent_m3=s.diagnostics.routing_fill_equivalent_m3;
      s.diagnostics=diagnostics;
      s.index=output;
      s.elapsed_seconds=end;
      s.time_years=output*r.dt_years;
      for (unsigned i=0;i<n;++i) {
        s.discharge_m3_s[i]=water_sum[i]/(end-start);
        s.sediment_flux_m3_s[i]=solid_sum[i]/(end-start);
      }
      areas(g, s, order);
      depths(g, s);
      h.snapshots.push_back(s);
    }
    auto o=stream();
    o<<"fnv1a64-"<<std::hex<<std::setw(16)<<std::setfill('0')<<seed_fingerprint(catchment_recipe_json(h));
    h.recipe_id=o.str();
    return h;
  }
  CatchmentSurfaceQuery query_catchment_surface(const CatchmentHistory&h, unsigned snapshot, double x, double y) {
    const double half=h.recipe.width_m/2;
    if(snapshot>=h.snapshots.size() || !range(x,-half,half) || !range(y,-half,half))throw std::invalid_argument("surface query outside regional domain");
    const auto&z=h.snapshots[snapshot].ground_z_m;
    for (unsigned index=0;index<h.grid.triangles.size();++index) {
      auto t=h.grid.triangles[index];
      auto a=h.grid.positions_xy_m[t[0]], b=h.grid.positions_xy_m[t[1]], c=h.grid.positions_xy_m[t[2]];
      double det=(b[0]-a[0])*(c[1]-a[1])-(c[0]-a[0])*(b[1]-a[1]);
      double v=((x-a[0])*(c[1]-a[1])-(c[0]-a[0])*(y-a[1]))/det;
      double w=((b[0]-a[0])*(y-a[1])-(x-a[0])*(b[1]-a[1]))/det;
      double u=1-v-w;
      if (u < -1e-10 || v < -1e-10 || w < -1e-10)continue;
      CatchmentSurfaceQuery q;
      q.triangle_id=index;
      q.node_ids=t;
      q.barycentric= {
        u, v, w
      };
      q.point_local_m= {
        x, y, u*z[t[0]]+v*z[t[1]]+w*z[t[2]]
      };
      q.normal_local_unit=unit(cross( {
        b[0]-a[0], b[1]-a[1], z[t[1]]-z[t[0]]
      },
      {
        c[0]-a[0], c[1]-a[1], z[t[2]]-z[t[0]]
      }));
      q.point_planet_m=add(h.frame.origin_planet_m, add(mul(h.frame.east_unit, x), add(mul(h.frame.north_unit, y), mul(h.frame.up_unit, q.point_local_m[2]))));
      return q;
    }
    throw std::runtime_error("no containing regional triangle");
  }
  std::string catchment_recipe_json(const CatchmentHistory&h) {
    auto o=stream();
    const auto&r=h.recipe;
    o<<"{\"schema_version\":"<<quote(catchment_schema_version)<<",\"model_version\":"<<quote(catchment_model_version)
        <<",\"core_version\":"<<quote(version())<<",\"case_name\":"<<quote(r.case_name);
    FIELD(epoch_index);
    FIELD(source_cell);
    FIELD(resolution);
    FIELD(steps);
    FIELD(width_m);
    FIELD(dt_years);
    FIELD(rain_m_per_year);
    FIELD(erosion_m_per_year);
    FIELD(runoff_fraction);
    FIELD(discharge_reference_m3_s);
    FIELD(discharge_exponent);
    FIELD(slope_exponent);
    FIELD(transport_coefficient);
    FIELD(initial_sediment_m);
    FIELD(bedrock_inventory_m);
    FIELD(relief_m);
    FIELD(transverse_relief_m);
    FIELD(coastal_depth_m);
    FIELD(plane_slope);
    FIELD(lake_center_u);
    FIELD(lake_center_v);
    FIELD(lake_radius_fraction);
    FIELD(lake_floor_m);
    FIELD(lake_bowl_rise_m);
    FIELD(initial_lake_water_m3);
    FIELD(coastal_retention_fraction);
    FIELD(max_ground_change_m);
    FIELD(receiver_drop_fraction);
    FIELD(routing_tolerance_m);
    FIELD(ledger_relative_tolerance);
    FIELD(max_internal_steps);
    FIELD(max_node_work);
    o<<",\"sediment_porosity\":0,\"sea_level_m\":0,\"seconds_per_year\":"<<seconds_per_year <<",\"ground_rule\":\"conditioned-case-formulas-v1\",\"routing_rule\":\"triangle-edge-minimax-steepest-lexicographic-v1\""
        <<",\"rim_rule\":\"initial-lowest-adjacent-rim-fixed-protected-v1\",\"lake_deposition_rule\":\"uniform-over-wet-lumped-area\""
        <<",\"integrator\":\"explicit-frozen-ground-event-split-then-morphology-and-displacement\"" <<",\"parent_recipe_id\":"
        <<quote(h.global_recipe_id)<<",\"parent_recipe\":"<<h.global_recipe <<",\"selected_parent_cell\":{\"id\":"
        <<h.global_cell.id<<",\"plate_id\":"<<h.global_cell.plate_id <<",\"dominant_packet_id\":"<<h.global_cell.dominant_packet_id
        <<",\"continental_fraction\":"<<h.global_cell.continental_fraction <<",\"thickness_m\":"<<h.global_cell.thickness_m
        <<",\"mean_age_myr\":"<<h.global_cell.mean_age_myr<<"},\"inflows\":[";
    for (unsigned i=0;i<r.inflows.size();++i) {
      if(i)o<<',';
      const auto&p=r.inflows[i];
      o<<"{\"node_id\":"<<p.node_id<<",\"water_m3_s\":"<<p.water_m3_s<<",\"solid_m3_s\":"<<p.solid_m3_s<<'}';
    }
    o<<"]}";
    return o.str();
  }
  namespace {
    void water_json(std::ostream&o, const CatchmentWaterLedger&r) {
      o<<"{\"initial_storage_m3\":"<<r.initial_storage_m3;
      FIELD(precipitation_m3);
      FIELD(boundary_inflow_m3);
      FIELD(infiltration_export_m3);
      FIELD(ocean_export_m3);
      FIELD(present_storage_m3);
      FIELD(residual_m3);
      o<<'}';
    }
    void solid_json(std::ostream&o, const CatchmentSolidLedger&r) {
      o<<"{\"initial_bedrock_m3\":"<<r.initial_bedrock_m3;
      FIELD(initial_sediment_m3);
      FIELD(boundary_inflow_m3);
      FIELD(export_m3);
      FIELD(present_bedrock_m3);
      FIELD(present_sediment_m3);
      FIELD(residual_m3);
      FIELD(bedrock_eroded_m3);
      FIELD(sediment_reentrained_m3);
      FIELD(deposited_m3);
      o<<'}';
    }
    void diagnostics_json(std::ostream&o, const CatchmentDiagnostics&r) {
      o<<"{\"internal_steps\":"<<r.internal_steps;
      FIELD(routing_changed_nodes);
      FIELD(max_routing_raise_m);
      FIELD(routing_fill_equivalent_m3);
      FIELD(max_ground_change_m);
      FIELD(lake_spill_m3);
      FIELD(lake_displacement_spill_m3);
      FIELD(stability_limited_steps);
      FIELD(max_water_residual_m3);
      FIELD(max_solid_residual_m3);
      FIELD(water_roundoff_m3);
      FIELD(solid_roundoff_m3);
      o<<'}';
    }
    void lake_json(std::ostream&o, const std::optional<CatchmentLake>&lake) {
      if (!lake) {
        o<<"null";
        return;
      }
      const auto&r=*lake;
      o<<"{\"id\":"<<r.id;
      FIELD(level_m);
      FIELD(stored_water_m3);
      FIELD(capacity_to_spill_m3);
      FIELD(spill_z_m);
      FIELD(spill_receiver_id);
      FIELD(is_closed);
      o<<'}';
    }
  }
  std::string catchment_history_json(const CatchmentHistory&h) {
    auto o=stream();
    o<<"{\"schema_version\":"<<quote(catchment_schema_version)<<",\"model_version\":"<<quote(catchment_model_version)
        <<",\"recipe_id\":"<<quote(h.recipe_id)<<",\"recipe\":"<<catchment_recipe_json(h) <<",\"global_source\":{\"recipe_id\":"
        <<quote(h.global_recipe_id)<<",\"schema_version\":"<<quote(global_schema_version) <<",\"model_version\":"
        <<quote(global_model_version)<<",\"recipe\":"<<h.global_recipe <<",\"epoch_index\":"<<h.recipe.epoch_index
        <<",\"time_myr\":"<<h.global_time_myr<<",\"elapsed_seconds\":"<<h.global_elapsed_seconds <<",\"cell_id\":"
        <<h.global_cell.id<<",\"plate_id\":"<<h.global_cell.plate_id<<",\"dominant_packet_id\":"<<h.global_cell.dominant_packet_id
        <<",\"continental_fraction\":"<<h.global_cell.continental_fraction<<",\"thickness_m\":"<<h.global_cell.thickness_m
        <<",\"mean_age_myr\":"<<h.global_cell.mean_age_myr<<'}' <<",\"scope\":\"Conditioned planar catchment anchored to a coarse global epoch. Explicit simple reservoir and conservative solid transfers; prescribed regional relief, no calibrated landscape, generic nested lakes, groundwater, terrain streaming or production collision.\""
        <<",\"units\":{\"length\":\"m\",\"area\":\"m2\",\"volume\":\"m3\",\"discharge\":\"m3/s\",\"elapsed_time\":\"s\",\"regional_time\":\"years\",\"seconds_per_year\":"
        <<seconds_per_year <<",\"flux_semantics\":\"Node fluxes are preceding-output-interval means; initial snapshot flux is zero. Displaced lake water is routed at morphology substep end without repeated incision.\""
        <<",\"diagnostic_semantics\":\"Ledgers cumulative. Internal steps, retries, receiver changes and spill volumes per output interval; ground change and residuals interval maxima; routing elevations/fill and drainage areas describe snapshot end. Sea depth is external-ocean visualization, excluded from finite lake storage.\"}"
        <<",\"frame\":{\"height_datum\":\"local tangent plane\"";
    {
      const auto&r=h.frame;
      FIELD(origin_planet_m);
      FIELD(east_unit);
      FIELD(north_unit);
      FIELD(up_unit);
      FIELD(planar_radial_offset_bound_m);
    }
    o<<"},\"grid\":{\"node_count\":"<<h.grid.positions_xy_m.size();
    {
      const auto&r=h.grid;
      FIELD(resolution);
      FIELD(positions_xy_m);
      FIELD(triangles);
      FIELD(node_area_m2);
      FIELD(base_z_m);
      FIELD(boundary_type);
      FIELD(authored_lake_mask);
      FIELD(sea_level_m);
      FIELD(protected_rim);
    }
    o<<"},\"snapshots\":[";
    for (unsigned index=0;index<h.snapshots.size();++index) {
      if(index)o<<',';
      const auto&r=h.snapshots[index];
      o<<"{\"index\":"<<r.index;
      FIELD(elapsed_seconds);
      FIELD(time_years);
      FIELD(bedrock_z_m);
      FIELD(sediment_solid_m3);
      FIELD(ground_z_m);
      FIELD(routing_z_m);
      FIELD(routing_rank);
      FIELD(receiver_id);
      FIELD(drainage_area_m2);
      FIELD(discharge_m3_s);
      FIELD(sediment_flux_m3_s);
      FIELD(lake_id);
      FIELD(water_depth_m);
      o<<",\"lake\":";
      lake_json(o, r.lake);
      o<<",\"water_ledger\":";
      water_json(o, r.water_ledger);
      o<<",\"solid_ledger\":";
      solid_json(o, r.solid_ledger);
      o<<",\"diagnostics\":";
      diagnostics_json(o, r.diagnostics);
      o<<'}';
      if(o.tellp()>static_cast<std::streamoff>(max_catchment_json_bytes))throw std::length_error("regional JSON exceeds 16 MiB bound");
    }
    o<<"],\"events\":[";
    for (unsigned i=0;i<h.events.size();++i) {
      if(i)o<<',';
      const auto&r=h.events[i];
      o<<"{\"kind\":"<<quote(r.kind);
      FIELD(start_elapsed_seconds);
      FIELD(end_elapsed_seconds);
      FIELD(node_id);
      FIELD(water_m3);
      FIELD(solid_m3);
      o<<'}';
    }
    o<<"]}";
    auto out=o.str();
    if(out.size()>max_catchment_json_bytes)throw std::length_error("regional JSON exceeds 16 MiB bound");
    return out;
  }
#undef FIELD
}
// namespace planet
